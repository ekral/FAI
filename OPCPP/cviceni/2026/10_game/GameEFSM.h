#pragma once

#include "Player.h"

using PlayerT = Player<4>;

enum class State
{
  LOTTERY_INIT,
  LOTTERY_RUNNING,
  LOTTERY_DISPLAY_WIN,
  NAME_ENTRY,
  TOP_TEN
};

enum class StatePhase 
{
  ENTRY,
  RUN
};

enum class Event
{
  NONE,
  LOTTERY_STOP,
  LOTTERY_TIMER,
  LOTTERY_DISPLAY_TIMEOUT,
  NAME_CURSOR_NEXT,
  NAME_CHAR_INCREMENT,
  NAME_CONFIRM,
  TOP_TEN_STOP
};

struct GameEFSM
{
  State state = State::LOTTERY_INIT;
  StatePhase statePhase = StatePhase::ENTRY;

  // LOTTERY

  static constexpr int roundNumberMax = 3;
  const int* wins;
  const int wins_length;

  int roundNumber = 0;
  int win = 0;
  int totalWin = 0;
  int winIndex = 0;
  
  // NAME_ENTRY
  
  PlayerT player;
  int charIndex = 0;

  // TOP_TEN

  static constexpr int maxPlayers = 10;
  int playersCount = 0;
  PlayerT players[maxPlayers];

  template<int N>
  explicit GameEFSM(const int (&wins)[N]) : wins(wins), wins_length(N) {}

private:
  State handleLotteryInit(Event)
  {
    roundNumber = 0;
    win = 0;
    totalWin = 0;

    return State::LOTTERY_RUNNING;
  }

  State handleLotteryRunning(Event event)
  {
    State newState = State::LOTTERY_RUNNING;

    if(statePhase == StatePhase::ENTRY)
    {
      ++roundNumber;
      winIndex = 0;
    }

    switch(event)
    {
      case Event::LOTTERY_STOP:
        win = wins[winIndex];
        totalWin += win;

        newState = State::LOTTERY_DISPLAY_WIN;
        break;
      case Event::LOTTERY_TIMER:
        ++winIndex;

        if(winIndex > wins_length - 1)
        {
          winIndex = 0;
        }
        break;
    }

    return newState;
  }

  State handleLotteryDisplayWin(Event event)
  {
    State newState = State::LOTTERY_DISPLAY_WIN;

    switch(event)
    {
      case Event::LOTTERY_DISPLAY_TIMEOUT:
        if(roundNumber >= roundNumberMax)
        {
          player.score = totalWin;
          newState = State::NAME_ENTRY;
        }
        else
        {
          newState = State::LOTTERY_RUNNING;
        }
        break;
    }

    return newState;
  }

  State handleNameEntry(Event event)
  {
    State newState = State::NAME_ENTRY;

    if(statePhase == StatePhase::ENTRY)
    {
      charIndex = 0;
      player.clearName();
    }

    switch(event)
    {
      case Event::NAME_CURSOR_NEXT:
        ++charIndex;
    
        if(charIndex >= player.nameLength())
        {
          charIndex = 0;
        }
        break;
      case Event::NAME_CHAR_INCREMENT:
        ++player.name[charIndex];
  
        if(player.name[charIndex] > 'Z')
        {
          player.name[charIndex] = 'A';
        }
        break;
      case Event::NAME_CONFIRM:
        newState = State::TOP_TEN;
        break;
    }

    return newState;
  }

  State handleTopTen(Event event)
  {
    State newState = State::TOP_TEN;

    if(statePhase == StatePhase::ENTRY)
    {
      // TODO
    }

    switch(event)
    {
      case Event::TOP_TEN_STOP:
        newState = State::LOTTERY_INIT;
        break;
    }   

    return newState;
  }

public:
  void update(Event event)
  {
    State newState;

    switch(state)
    {
      case State::LOTTERY_INIT:
        newState = handleLotteryInit(event);
        break;
      case State::LOTTERY_RUNNING:
        newState = handleLotteryRunning(event);
        break;
      case State::LOTTERY_DISPLAY_WIN:
        newState = handleLotteryDisplayWin(event);
        break;
      case State::NAME_ENTRY:
        newState = handleNameEntry(event);
        break;
      case State::TOP_TEN:
        newState = handleTopTen(event);
        break;
    }

    if (newState != state)
    {
      state = newState;
      statePhase = StatePhase::ENTRY;
    }
    else
    {
      statePhase = StatePhase::RUN;
    }
  }
};
