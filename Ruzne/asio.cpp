#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <avrt.h>
#include <iostream>
#include <vector>
#include <atomic>
#include <thread>
#include <cmath>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "avrt.lib")

// Jednoduchý Lock-free Ring Buffer pro float vzorky
class RingBuffer {
public:
    RingBuffer(size_t capacity) : buffer(capacity, 0.0f), cap(capacity), readIdx(0), writeIdx(0) {}

    size_t availableToRead() const {
        return writeIdx.load(std::memory_order_acquire) - readIdx.load(std::memory_order_relaxed);
    }

    size_t availableToWrite() const {
        return cap - availableToRead();
    }

    void write(const float* data, size_t count) {
        size_t w = writeIdx.load(std::memory_order_relaxed);
        for (size_t i = 0; i < count; ++i) {
            buffer[(w + i) % cap] = data[i];
        }
        writeIdx.store(w + count, std::memory_order_release);
    }

    void read(float* dest, size_t count) {
        size_t r = readIdx.load(std::memory_order_relaxed);
        for (size_t i = 0; i < count; ++i) {
            dest[i] = buffer[(r + i) % cap];
        }
        readIdx.store(r + count, std::memory_order_release);
    }

    // Zahodí vzorky, pokud se buffer moc plní (prevence rostoucí latence)
    void drop(size_t count) {
        readIdx.fetch_add(count, std::memory_order_release);
    }

private:
    std::vector<float> buffer;
    size_t cap;
    std::atomic<size_t> readIdx;
    std::atomic<size_t> writeIdx;
};

std::atomic<bool> g_running{ true };

// Pomocná funkce pro inicializaci IAudioClient3 v Low-Latency režimu
HRESULT InitLowLatencyClient(IMMDevice* device, IAudioClient3** outClient, WAVEFORMATEX** outFormat, HANDLE* outEvent) {
    HRESULT hr = device->Activate(__uuidof(IAudioClient3), CLSCTX_ALL, NULL, (void**)outClient);
    if (FAILED(hr)) return hr;

    WAVEFORMATEX* pwfx = nullptr;
    hr = (*outClient)->GetMixFormat(&pwfx);
    if (FAILED(hr)) return hr;
    *outFormat = pwfx;

    UINT32 defaultPeriod, fundamentalPeriod, minPeriod, maxPeriod;
    hr = (*outClient)->GetSharedModeEnginePeriod(pwfx, &defaultPeriod, &fundamentalPeriod, &minPeriod, &maxPeriod);
    if (FAILED(hr)) return hr;

    // Inicializace s nejmenší podporovanou periodou (minPeriod) a řízením událostmi
    hr = (*outClient)->InitializeSharedAudioStream(
        AUDCLNT_STREAMFLAGS_EVENTCALLBACK,
        minPeriod,
        pwfx,
        NULL
    );
    if (FAILED(hr)) return hr;

    *outEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
    hr = (*outClient)->SetEventHandle(*outEvent);
    return hr;
}

// Vlákno pro čtení ze vstupu (Capture)
void CaptureThread(IMMDevice* device, RingBuffer* ringBuffer) {
    CoInitializeEx(NULL, COINIT_MULTITHREADED);

    // Zvýšení priority vlákna pro audio (zabraňuje praskání)
    DWORD taskIndex = 0;
    HANDLE hTask = AvSetMmThreadCharacteristicsW(L"Pro Audio", &taskIndex);

    IAudioClient3* client = nullptr;
    WAVEFORMATEX* pwfx = nullptr;
    HANDLE hEvent = NULL;

    if (FAILED(InitLowLatencyClient(device, &client, &pwfx, &hEvent))) {
        std::cerr << "Chyba inicializace Capture zarizeni!\n";
        return;
    }

    IAudioCaptureClient* captureClient = nullptr;
    client->GetService(__uuidof(IAudioCaptureClient), (void**)&captureClient);

    UINT32 channels = pwfx->nChannels;
    client->Start();

    while (g_running) {
        WaitForSingleObject(hEvent, 100);

        UINT32 packetLength = 0;
        captureClient->GetNextPacketSize(&packetLength);

        while (packetLength != 0) {
            BYTE* pData = nullptr;
            UINT32 numFramesAvailable = 0;
            DWORD flags = 0;

            captureClient->GetBuffer(&pData, &numFramesAvailable, &flags, NULL, NULL);

            size_t totalSamples = numFramesAvailable * channels;
            if (ringBuffer->availableToWrite() >= totalSamples) {
                if (flags & AUDCLNT_BUFFERFLAGS_SILENT) {
                    std::vector<float> silence(totalSamples, 0.0f);
                    ringBuffer->write(silence.data(), totalSamples);
                } else {
                    ringBuffer->write(reinterpret_cast<float*>(pData), totalSamples);
                }
            }

            captureClient->ReleaseBuffer(numFramesAvailable);
            captureClient->GetNextPacketSize(&packetLength);
        }
    }

    client->Stop();
    CloseHandle(hEvent);
    CoTaskMemFree(pwfx);
    captureClient->Release();
    client->Release();
    if (hTask) AvRevertMmThreadCharacteristics(hTask);
    CoUninitialize();
}

// Vlákno pro zápis na výstup (Render)
void RenderThread(IMMDevice* device, RingBuffer* ringBuffer) {
    CoInitializeEx(NULL, COINIT_MULTITHREADED);

    DWORD taskIndex = 0;
    HANDLE hTask = AvSetMmThreadCharacteristicsW(L"Pro Audio", &taskIndex);

    IAudioClient3* client = nullptr;
    WAVEFORMATEX* pwfx = nullptr;
    HANDLE hEvent = NULL;

    if (FAILED(InitLowLatencyClient(device, &client, &pwfx, &hEvent))) {
        std::cerr << "Chyba inicializace Render zarizeni!\n";
        return;
    }

    IAudioRenderClient* renderClient = nullptr;
    client->GetService(__uuidof(IAudioRenderClient), (void**)&renderClient);

    UINT32 bufferFrameCount = 0;
    client->GetBufferSize(&bufferFrameCount);
    UINT32 channels = pwfx->nChannels;

    // Cílové naplnění ring bufferu (cca 2x velikost výstupního bufferu jako rezerva proti jitteru)
    const size_t targetSamples = bufferFrameCount * channels * 2;

    client->Start();

    while (g_running) {
        WaitForSingleObject(hEvent, 100);

        UINT32 numFramesPadding = 0;
        client->GetCurrentPadding(&numFramesPadding);

        UINT32 numFramesAvailable = bufferFrameCount - numFramesPadding;
        if (numFramesAvailable == 0) continue;

        BYTE* pData = nullptr;
        renderClient->GetBuffer(numFramesAvailable, &pData);
        float* outFloat = reinterpret_cast<float*>(pData);

        size_t samplesNeeded = numFramesAvailable * channels;
        size_t available = ringBuffer->availableToRead();

        // Jednoduchá ochrana proti jitteru (driftu):
        // Pokud se v bufferu nahromadilo moc dat, část zahodíme, aby nerostla latence
        if (available > targetSamples * 2) {
            ringBuffer->drop(available - targetSamples);
            available = ringBuffer->availableToRead();
        }

        if (available >= samplesNeeded) {
            ringBuffer->read(outFloat, samplesNeeded);
        } else {
            // Podtečení bufferu (např. při startu) -> doplníme ticho
            std::fill(outFloat, outFloat + samplesNeeded, 0.0f);
        }

        renderClient->ReleaseBuffer(numFramesAvailable, 0);
    }

    client->Stop();
    CloseHandle(hEvent);
    CoTaskMemFree(pwfx);
    renderClient->Release();
    client->Release();
    if (hTask) AvRevertMmThreadCharacteristics(hTask);
    CoUninitialize();
}

int main() {
    CoInitializeEx(NULL, COINIT_MULTITHREADED);

    IMMDeviceEnumerator* enumerator = nullptr;
    CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&enumerator);

    IMMDevice* captureDevice = nullptr;
    IMMDevice* renderDevice = nullptr;

    // Získání výchozího vstupu a výstupu
    enumerator->GetDefaultAudioEndpoint(eCapture, eConsole, &captureDevice);
    enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &renderDevice);

    // Ring buffer s kapacitou pro cca 1 sekundy audia (48000 Hz * 2 kanály)
    RingBuffer ringBuffer(48000 * 2);

    std::cout << "Spoustim Low-Latency WASAPI passthrough. Stisknete ENTER pro ukonceni...\n";

    std::thread tCap(CaptureThread, captureDevice, &ringBuffer);
    std::thread tRen(RenderThread, renderDevice, &ringBuffer);

    std::cin.get();
    g_running = false;

    tCap.join();
    tRen.join();

    captureDevice->Release();
    renderDevice->Release();
    enumerator->Release();
    CoUninitialize();

    return 0;
}
