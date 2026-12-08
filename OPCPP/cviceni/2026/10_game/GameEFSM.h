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

  void changeState(State newState)
  {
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

  void handleLotteryInit(Event)
  {
    roundNumber = 0;
    win = 0;
    totalWin = 0;

    changeState(State::LOTTERY_RUNNING);
  }

  void handleLotteryRunning(Event event)
  {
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

        changeState(State::LOTTERY_DISPLAY_WIN);
        break;
      case Event::LOTTERY_TIMER:
        ++winIndex;

        if(winIndex > wins_length - 1)
        {
          winIndex = 0;
        }

        changeState(State::LOTTERY_RUNNING);
        break;
      default:
        changeState(State::LOTTERY_RUNNING);
        break;
    }
  }

  void handleLotteryDisplayWin(Event event)
  {
    switch(event)
    {
      case Event::LOTTERY_DISPLAY_TIMEOUT:
        if(roundNumber >= roundNumberMax)
        {
          player.score = totalWin;
          changeState(State::NAME_ENTRY);
        }
        else
        {
          changeState(State::LOTTERY_RUNNING);
        }
        break;
      default:
        changeState(State::LOTTERY_DISPLAY_WIN);
        break;
    }
  }

  void handleNameEntry(Event event)
  {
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
        
        changeState(State::NAME_ENTRY);
        break;
      case Event::NAME_CHAR_INCREMENT:
        ++player.name[charIndex];
  
        if(player.name[charIndex] > 'Z')
        {
          player.name[charIndex] = 'A';
        }
        
        changeState(State::NAME_ENTRY);
        break;
      case Event::NAME_CONFIRM:
        changeState(State::TOP_TEN);
        break;
      default:
        changeState(State::NAME_ENTRY);
        break;
    }   
  }

  void handleTopTen(Event event)
  {
    if(statePhase == StatePhase::ENTRY)
    {
      // TODO
    }

    switch(event)
    {
      case Event::TOP_TEN_STOP:
        changeState(State::LOTTERY_INIT);
        break;
      default:
        changeState(State::TOP_TEN);
        break;
    }   
  }

  void update(Event event)
  {
    switch(state)
    {
      case State::LOTTERY_INIT:
        handleLotteryInit(event);
        break;
      case State::LOTTERY_RUNNING:
        handleLotteryRunning(event);
        break;
      case State::LOTTERY_DISPLAY_WIN:
        handleLotteryDisplayWin(event);
        break;
      case State::NAME_ENTRY:
        handleNameEntry(event);
        break;
      case State::TOP_TEN:
        handleTopTen(event);
        break;
    }
  }
};
