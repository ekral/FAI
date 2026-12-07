#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include "PwmOutput.h"
#include "Button.h"
#include "GameEFSM.h"

Button buttonYellow(8, 30, HIGH);
Button buttonGray(12, 30, HIGH);
PwmOutput led(11, 64, 8);
constexpr int led_length = 16;
LiquidCrystal_I2C lcd(0x27, led_length, 2);
constexpr int wins[led_length] = {0,3,3,0,0,0,0,7,0,0,0,0,1,1,1,0};
GameEFSM game(wins);

constexpr int lotteryPeriod = 64;
constexpr int winDisplayDuration = 2000;
unsigned long lastTime = 0;

void setup() 
{
  lcd.init();
  lcd.backlight();
  lcd.cursor();
  
  buttonYellow.init();
  buttonGray.init();

  led.init();
}

void loop() 
{
  PressState clickYellow = buttonYellow.detect();
  PressState clickGray   = buttonGray.detect();

  switch(game.state)
  {
    case State::LOTTERY_INIT:
      game.handleLotteryInit();
      break;

    case State::LOTTERY_RUNNING:
      if(game.statePhase == StatePhase::ENTRY) 
      {
        game.handleLotteryRunning(Event::NONE);

        lcd.setCursor(0, 0);
        for(int i = 0; i < game.wins_length; i++)
        {
          lcd.print(game.wins[i] == 0 ? ' ' : '+');
        }

        lcd.setCursor(0, 1);
        lcd.print("round: ");
        lcd.print(game.roundNumber);
        lcd.print("       ");
        lcd.setCursor(0, 0);

        lastTime = millis();
      }

      if(clickGray == PressState::SHORT)
      {
        game.handleLotteryRunning(Event::LOTTERY_STOP);
      }
      else if((millis() - lastTime) > lotteryPeriod)
      {
        game.handleLotteryRunning(Event::LOTTERY_TIMER);
        lcd.setCursor(game.winIndex, 0);
        lastTime = millis();
      }
      break;

    case State::LOTTERY_DISPLAY_WIN:
      if(game.statePhase == StatePhase::ENTRY) 
      {
        game.handleLotteryDisplayWin(Event::NONE);

        lcd.setCursor(0, 1);
        lcd.print("total win: ");
        lcd.print(game.totalWin);
        lcd.setCursor(game.winIndex, 0);
        lcd.print(game.win);

        lastTime = millis();
      }

      if((millis() - lastTime) > winDisplayDuration)
      {
        game.handleLotteryDisplayWin(Event::LOTTERY_DISPLAY_TIMEOUT);
      }
      break;

    case State::NAME_ENTRY:
      if(game.statePhase == StatePhase::ENTRY) 
      {
        game.handleNameEntry(Event::NONE);

        lcd.setCursor(0, 1);
        lcd.print("total win: ");
        lcd.print(game.player.score);
        lcd.setCursor(0, 0);
        lcd.print(game.player.name);
        lcd.print("            ");
        lcd.setCursor(0, 0);
      }

      if(clickGray == PressState::SHORT)
      {
        game.handleNameEntry(Event::NAME_CHAR_INCREMENT);

        lcd.setCursor(game.charIndex, 0);
        lcd.print(game.player.name[game.charIndex]);
        lcd.setCursor(game.charIndex, 0);
      }
      else
      {
        switch(clickYellow)
        {
          case PressState::SHORT:
            game.handleNameEntry(Event::NAME_CURSOR_NEXT);
            lcd.setCursor(game.charIndex, 0);
            break;
          case PressState::LONG:
            game.handleNameEntry(Event::NAME_CONFIRM);
            break;
          default:
            break;
        }
      }
      break;

    case State::TOP_TEN:
      if(game.statePhase == StatePhase::ENTRY) 
      {
        game.handleTopTen(Event::NONE);

        // TODO: vypsat game.players
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print(game.player.name);
        lcd.setCursor(0, 1);
        lcd.print(game.player.score);
      }

      if(clickYellow == PressState::LONG)
      {
        game.handleTopTen(Event::TOP_TEN_STOP);
      }
      break;
  }
}