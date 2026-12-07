#include <variant>
#include <optional>
#include <string>
#include <iostream>
#include <vector>

// Události zůstávají stejné
struct EventStart { int initial_value; };
struct EventData  { std::string payload; };
struct EventStop  {};
using Event = std::variant<EventStart, EventData, EventStop>;

// Dopředná deklarace
struct StateIdle;
struct StateActive;

using State = std::variant<StateIdle, StateActive>;
// Návratový typ je nyní optional!
using Transition = std::optional<State>; 

struct StateIdle {
    Transition update(const EventStart& e) {
        std::cout << "Idle -> Active\n";
        // Vracíme nový stav (dojde k přesunu/konstrukci nového stavu)
        return StateActive{e.initial_value, {}}; 
    }

    template <typename T>
    Transition update(const T&) {
        // Žádná změna stavu = žádná kopie, vracíme "nic"
        return std::nullopt; 
    }
};

struct StateActive {
    int counter;
    std::vector<std::string> heavy_buffer; // Těžký objekt, který nechceme kopírovat!

    Transition update(const EventData& e) {
        counter++;
        heavy_buffer.push_back(e.payload); // Modifikujeme stav přímo na místě (in-place)
        std::cout << "Active: ulozeno '" << e.payload << "'\n";
        
        // Zůstáváme v StateActive -> vracíme nullopt, heavy_buffer se NEKOPÍRUJE
        return std::nullopt; 
    }

    Transition update(const EventStop&) {
        std::cout << "Active -> Idle\n";
        // Přechod do jiného stavu -> vytvoří se StateIdle (a heavy_buffer se korektně uvolní)
        return StateIdle{}; 
    }

    template <typename T>
    Transition update(const T&) {
        return std::nullopt;
    }
};

class Machine {
private:
    State actual_state = StateIdle{};

public:
    void dispatch(const Event& event) {
        // Získáme volitelný nový stav
        Transition next_state = std::visit(
            [](auto& state, const auto& ev) -> Transition {
                return state.update(ev);
            },
            actual_state, 
            event
        );

        // Přepíšeme actual_state POUZE tehdy, pokud došlo k přechodu
        if (next_state.has_value()) {
            actual_state = std::move(*next_state);
        }
    }
};

