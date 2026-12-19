#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <avrt.h>
#include <iostream>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "avrt.lib")

// Pomocné makro pro uvolnění COM objektů
#define SAFE_RELEASE(punk) if ((punk) != NULL) { (punk)->Release(); (punk) = NULL; }

void StartLowLatencyAudio() {
    CoInitializeEx(NULL, COINIT_MULTITHREADED);

    IMMDeviceEnumerator* pEnumerator = NULL;
    IMMDevice* pDevice = NULL;
    IAudioClient* pAudioClient = NULL;
    IAudioRenderClient* pRenderClient = NULL;

    // 1. Získání výchozího zvukového výstupu
    CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&pEnumerator);
    pEnumerator->GetDefaultAudioEndpoint(eRender, eConsole, &pDevice);
    pDevice->Activate(__uuidof(IAudioClient), CLSCTX_ALL, NULL, (void**)&pAudioClient);

    // 2. Zjištění minimální latence (periody) hardwaru
    REFERENCE_TIME hnsDefaultDevicePeriod = 0;
    REFERENCE_TIME hnsMinimumDevicePeriod = 0;
    pAudioClient->GetDevicePeriod(&hnsDefaultDevicePeriod, &hnsMinimumDevicePeriod);

    // 3. Nastavení formátu (v exclusive módu musí přesně sedět s podporou HW!)
    // Zde bereme mix formát jako výchozí bod, ale v praxi je často nutné zkusit standardní PCM (např. 48kHz, 16/24/32 bit)
    WAVEFORMATEX* pwfx = NULL;
    pAudioClient->GetMixFormat(&pwfx); 

    // Převod na standardní PCM, pokud GetMixFormat vrátil IEEE_FLOAT, který ne všechny karty v exclusive režimu umí
    if (pwfx->wFormatTag == WAVE_FORMAT_EXTENSIBLE) {
        WAVEFORMATEXTENSIBLE* pwfex = (WAVEFORMATEXTENSIBLE*)pwfx;
        if (IsEqualGUID(pwfex->SubFormat, KSDATAFORMAT_SUBTYPE_IEEE_FLOAT)) {
            pwfex->SubFormat = KSDATAFORMAT_SUBTYPE_PCM;
            pwfex->Format.wBitsPerSample = 16; // nebo 24/32 dle podpory karty
            pwfex->Samples.wValidBitsPerSample = 16;
            pwfex->Format.nBlockAlign = (pwfex->Format.nChannels * pwfex->Format.wBitsPerSample) / 8;
            pwfex->Format.nAvgBytesPerSec = pwfex->Format.nSamplesPerSec * pwfex->Format.nBlockAlign;
        }
    }

    // 4. Inicializace v Exclusive + Event-Driven režimu
    HRESULT hr = pAudioClient->Initialize(
        AUDCLNT_SHAREMODE_EXCLUSIVE,
        AUDCLNT_STREAMFLAGS_EVENTCALLBACK,
        hnsMinimumDevicePeriod, // Velikost bufferu
        hnsMinimumDevicePeriod, // Periodicita (musí být stejná jako buffer)
        pwfx,
        NULL
    );

    // Ošetření chyby zarovnání bufferu (časté u některých ovladačů, např. Realtek/HDA)
    if (hr == AUDCLNT_E_BUFFER_SIZE_NOT_ALIGNED) {
        UINT32 nFramesInBuffer = 0;
        pAudioClient->GetBufferSize(&nFramesInBuffer);
        
        // Přepočet zarovnané velikosti zpět na REFERENCE_TIME (100ns jednotky)
        hnsMinimumDevicePeriod = (REFERENCE_TIME)((10000.0 * 1000 / pwfx->nSamplesPerSec * nFramesInBuffer) + 0.5);
        
        SAFE_RELEASE(pAudioClient);
        pDevice->Activate(__uuidof(IAudioClient), CLSCTX_ALL, NULL, (void**)&pAudioClient);
        
        hr = pAudioClient->Initialize(
            AUDCLNT_SHAREMODE_EXCLUSIVE,
            AUDCLNT_STREAMFLAGS_EVENTCALLBACK,
            hnsMinimumDevicePeriod,
            hnsMinimumDevicePeriod,
            pwfx,
            NULL
        );
    }

    if (FAILED(hr)) {
        std::cerr << "Inicializace selhala: " << std::hex << hr << std::endl;
        return;
    }

    // 5. Vytvoření a registrace události
    HANDLE hEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
    pAudioClient->SetEventHandle(hEvent);

    UINT32 bufferFrameCount = 0;
    pAudioClient->GetBufferSize(&bufferFrameCount);
    pAudioClient->GetService(__uuidof(IAudioRenderClient), (void**)&pRenderClient);

    // Před startem MUSÍME naplnit první buffer (např. tichem)
    BYTE* pData = NULL;
    pRenderClient->GetBuffer(bufferFrameCount, &pData);
    memset(pData, 0, bufferFrameCount * pwfx->nBlockAlign);
    pRenderClient->ReleaseBuffer(bufferFrameCount, 0);

    // 6. Zvýšení priority vlákna přes MMCSS (Multimedia Class Scheduler Service)
    DWORD taskIndex = 0;
    HANDLE hTask = AvSetMmThreadCharacteristicsW(L"Pro Audio", &taskIndex);

    pAudioClient->Start();

    // Zvuková smyčka
    bool running = true;
    while (running) {
        // Čekání na signál od zvukové karty
        DWORD waitResult = WaitForSingleObject(hEvent, 2000);
        if (waitResult != WAIT_OBJECT_0) break;

        pRenderClient->GetBuffer(bufferFrameCount, &pData);
        
        // ZDE ZAPIŠ SVÁ AUDIO DATA DO pData (počet samplů = bufferFrameCount)
        
        pRenderClient->ReleaseBuffer(bufferFrameCount, 0);
    }

    // Úklid
    pAudioClient->Stop();
    AvRevertMmThreadCharacteristics(hTask);
    CloseHandle(hEvent);
    CoTaskMemFree(pwfx);
    SAFE_RELEASE(pRenderClient);
    SAFE_RELEASE(pAudioClient);
    SAFE_RELEASE(pDevice);
    SAFE_RELEASE(pEnumerator);
    CoUninitialize();
}
