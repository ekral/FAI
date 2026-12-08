#include <cstdint>

enum class S : uint8_t { Idle, Running, Braking };

struct Ctx { int speed = 0; };          // proměnné EFSM

// události
struct Start { int speed; };
struct Stop  {};

// tagy stavů (compile-time obraz enumu S)
struct IdleT {};
struct RunningT {};
struct BrakingT {};

// tagy guardů (compile-time obraz stavu proměnných)
struct SpeedZero {};
struct SpeedPos  {};

// ---- PŘECHODY: jedno přetížení = jeden řádek tabulky ----
// on(stavTag, událost, kontext[, guardTag]) -> nový stav

S on(IdleT, const Start& e, Ctx& c) {
    c.speed = e.speed;
    return S::Running;
}
S on(IdleT, const Stop&, Ctx&) {            // explicitně ignorováno
    return S::Idle;
}

S on(RunningT, const Start&, Ctx&) {        // explicitně ignorováno
    return S::Running;
}
S on(RunningT, const Stop&, Ctx&, SpeedZero) {
    return S::Idle;
}
S on(RunningT, const Stop&, Ctx& c, SpeedPos) {
    --c.speed;
    return S::Braking;
}

S on(BrakingT, const Start&, Ctx&) {        // explicitně ignorováno
    return S::Braking;
}
S on(BrakingT, const Stop&, Ctx&, SpeedZero) {
    return S::Idle;
}
S on(BrakingT, const Stop&, Ctx& c, SpeedPos) {
    --c.speed;
    return S::Braking;
}

// ---- DISPATCH: runtime stav + runtime guard -> tagy ----

S handle(S s, Ctx& c, const Start& e) {
    switch (s) {
        case S::Idle:    return on(IdleT{},    e, c);
        case S::Running: return on(RunningT{}, e, c);
        case S::Braking: return on(BrakingT{}, e, c);
    }
    return s;
}

S handle(S s, Ctx& c, const Stop& e) {
    switch (s) {
        case S::Idle:
            return on(IdleT{}, e, c);
        case S::Running:
            if (c.speed == 0) return on(RunningT{}, e, c, SpeedZero{});
            else              return on(RunningT{}, e, c, SpeedPos{});
        case S::Braking:
            if (c.speed <= 0) return on(BrakingT{}, e, c, SpeedZero{});
            else              return on(BrakingT{}, e, c, SpeedPos{});
    }
    return s;
}

struct Machine {
    S   state = S::Idle;
    Ctx ctx;

    template <typename E>
    void dispatch(const E& e) { state = handle(state, ctx, e); }
};

int main() {
    Machine m;
    m.dispatch(Start{2});   // Idle -> Running
    m.dispatch(Stop{});     // Running -> Braking (speed 1)
    m.dispatch(Stop{});     // Braking -> Braking (speed 0)
    m.dispatch(Stop{});     // Braking -> Idle
}
