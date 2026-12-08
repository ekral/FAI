#include <cstdint>

// 1. Jednotlivé skupiny eventů
enum class TimerEvent : uint8_t { Tick, Timeout };
enum class ButtonEvent : uint8_t { Press, Release, LongPress };
enum class CommEvent : uint8_t { RxReady, TxDone, Error };

// 2. Tagged Union (vlastní lehká alternativa ke std::variant)
struct Event {
    enum class Type : uint8_t { Timer, Button, Comm } type;
    
    union {
        TimerEvent timer;
        ButtonEvent button;
        CommEvent comm;
    };

    // Konstruktory umožní předávat eventy přímo: machine.update(TimerEvent::Tick)
    constexpr Event(TimerEvent e) : type(Type::Timer), timer(e) {}
    constexpr Event(ButtonEvent e) : type(Type::Button), button(e) {}
    constexpr Event(CommEvent e) : type(Type::Comm), comm(e) {}
};

class StateMachine {
public:
    void update(Event event) { // Předává se hodnotou (velikost celé struktury jsou jen 2 bajty!)
        switch (event.type) {
            case Event::Type::Timer:
                handle(event.timer);
                break;
            case Event::Type::Button:
                handle(event.button);
                break;
            case Event::Type::Comm:
                handle(event.comm);
                break;
        }
    }

private:
    void handle(TimerEvent ev) { /* ... */ }
    void handle(ButtonEvent ev) { /* ... */ }
    void handle(CommEvent ev) { /* ... */ }
};
