#include <Wire.h>
#include <LiquidCrystal_I2C.h>

enum GameState
{
  LOTTERY_INIT,
  LOTTERY_RUNNING,
  LOTTERY_DISPLAY_WIN,
  NAME_ENTRY,
  TOP_TEN
};

struct Player
{
  char name[5] = {'A', 'A', 'A', 'A', '\0'};
  int score = 0;
};

enum PressState
{
  NONE,
  SHORT,
  LONG
};

struct EdgeDetector
{
private:
  const unsigned long minDuration;
  const bool targetState;

  int candidate;
  unsigned long candidateSince;
  int lastState;
  unsigned long lastStateTime;

public:
  EdgeDetector(unsigned long minDuration, bool targetState)
    : minDuration(minDuration), targetState(targetState)
  {

  }

  void init(int state, unsigned long time)
  {
    candidate = state;
    candidateSince = time;
    lastState = state;
    lastStateTime = time;
  }

  PressState detect(int state, unsigned long time)
  {
    if(state != candidate)
    {
      candidate = state;
      candidateSince = time;
    }
    else
    {
      unsigned long duration = time - candidateSince;

      if(duration > minDuration)
      {
        if(candidate != lastState)
        {
          lastState = candidate;

          if(candidate == targetState)
          { 
            return (time - lastStateTime > 1500) ? LONG : SHORT;
          }

          lastStateTime = time;
        }
      }
    }

    return NONE;
  }
};

struct PwmOutput
{
private:
  const int pin;
  int pulseWidth;
  const int step;

  void write()
  {
    analogWrite(pin, pulseWidth);
  }

public:
  PwmOutput(int pin, int pulseWidth, int step)
    : pin(pin), pulseWidth(pulseWidth), step(step)
  {
  }

  void init()
  {
    pinMode(pin, OUTPUT);
    write();
  }

  void increase()
  {
    pulseWidth += step;
    write();
  }

  void decrease()
  {
    pulseWidth -= step;
    write();
  }
};

struct DigitalInputPullup
{
private:
  int pin;
public:
  DigitalInputPullup(int pin) : pin(pin)
  {
  }

  void init()
  {
    pinMode(pin, INPUT_PULLUP);
  }

  bool read()
  {
     return digitalRead(pin);
  }
};

struct Button
{
private:
  DigitalInputPullup digitalInput;
  EdgeDetector edgeDetector;
public:
  Button(int pin, unsigned long minDuration, bool targetState)
    : digitalInput(pin), edgeDetector(minDuration, targetState)
  {
  }

  void init()
  {
    digitalInput.init();
    bool state = digitalInput.read();
    edgeDetector.init(state, millis());
  }

  PressState detect()
  {
    bool state = digitalInput.read();
    return edgeDetector.detect(state, millis());  
  }
};

Button buttonYellow(8, 30, HIGH);
Button buttonGray(12, 30, HIGH);
PwmOutput led(11, 64, 8);
constexpr int led_length = 16;
LiquidCrystal_I2C lcd(0x27, led_length, 2);

// eFSM

GameState state = LOTTERY_INIT;

// LOTTERY
constexpr int maxAttempts = 3;
constexpr int lotteryPeriod = 64;
constexpr int winDisplayDuration = 2000;

int roundCount = 1;
int wins[] = { 0,3,3,0,0,0,0,7,0,0,0,0,1,1,1,0};
int winIndex = 0;
unsigned long lastTime = 0;
int win = 0;
int totalWin = 0;

// NAME_ENTRY
Player player;
const int name_length = (sizeof(Player::name) / sizeof(char)) - 1;
int i = 0;

// TOP_TEN
constexpr int maxPlayers = 10;
int playersCount = 0;
int freeIndex = 0;
Player players[maxPlayers];
int indexes[maxPlayers];

void setup() 
{
  lcd.init();
  lcd.backlight();
  lcd.cursor();
  
  buttonYellow.init();
  buttonGray.init();

  led.init();
}

// Tohle mne resi entry akci
void ChangeState(GameState newState)
{
  switch(newState)
  {
    case LOTTERY_RUNNING:
    {
      lcd.setCursor(0, 0);

      for(int i = 0; i < led_length; i++)
      {
        int win = wins[i];

        if(win == 0)
        {
          lcd.print(' ');
        }
        else
        {
          lcd.print('+');
        }
      }

      lcd.setCursor(0, 1);
      lcd.print("round: ");
      lcd.print(roundCount); 
      lcd.print("       ");
      lcd.setCursor(0, 0);

      lastTime = millis();
      winIndex = 0;

      break;
    }

    case LOTTERY_DISPLAY_WIN:
    { 
      totalWin += win;

      lcd.setCursor(0, 1);
      lcd.print("total win: ");
      lcd.print(totalWin);
      lcd.setCursor(winIndex, 0);
      lcd.print(win);

      lastTime = millis();
      
      break;
    }

    case NAME_ENTRY:
    {
      for(int i = 0; i < name_length; i++)
      {
        player.name[i] = 'A';
      }

      player.score = totalWin; // TODO nastavit na win
 
      lcd.setCursor(0, 1);
      lcd.print("total win: ");
      lcd.print(player.score);
      lcd.setCursor(0, 0);
      lcd.print(player.name);
      lcd.print("            ");
      break;
    }

    case TOP_TEN:
      lcd.clear();
      
      
      if(playersCount == 0)
      {
        players[freeIndex] = player;

        if(playersCount < maxPlayers)
        {
          ++freeIndex;
          ++playersCount;
        }

        lcd.setCursor(0, 0);
        lcd.print(player.name);
        lcd.setCursor(0, 1);
        lcd.print(player.score);

      }
      break;
    default:
      break;
  }

  state = newState;
}

void nameEntry(PressState clickYellow, PressState clickGray)
{
  switch(clickYellow)
  {
    case SHORT:
      ++i;
      
      if(i > name_length - 1)
      {
        i = 0;
      }

      lcd.setCursor(i, 0);
      break;
    case LONG:
      lcd.setCursor(0, 0);
      ChangeState(TOP_TEN);
      return;
      break;
    default:
      break;
  }

  if(clickGray == SHORT)
  {
    ++player.name[i];
    
    if(player.name[i] > 'Z')
    {
      player.name[i] = 'A';
    }

    lcd.setCursor(i, 0);
    lcd.print(player.name[i]);
  }
}

void loop() 
{
  PressState clickYellow = buttonYellow.detect();
  PressState clickGray = buttonGray.detect();

  switch(state)
  {
    case LOTTERY_INIT:
    {
      roundCount = 1;
      totalWin = 0;
      ChangeState(LOTTERY_RUNNING);

      break;
    }

    case LOTTERY_RUNNING:
    {
      int duration = (millis() - lastTime);

      if(duration > lotteryPeriod)
      {
        ++winIndex;

        if(winIndex > led_length - 1)
        {
          winIndex = 0;
        }

        lcd.setCursor(winIndex, 0);

        lastTime = millis();
      }

      if(clickGray == SHORT)
      {
        win = wins[winIndex];

        ChangeState(LOTTERY_DISPLAY_WIN);
      }

      break;
    }

    case LOTTERY_DISPLAY_WIN:
    {
      int duration = (millis() - lastTime);

      if(duration > winDisplayDuration)
      {
        if(roundCount > 2)
        {
          ChangeState(NAME_ENTRY);
        }
        else
        {
          ++roundCount;
          ChangeState(LOTTERY_RUNNING);
        }
      } 

      break;
    }

    case NAME_ENTRY:
    {
      nameEntry(clickYellow, clickGray);
      break;
    }

    case TOP_TEN:
      if(clickYellow == LONG)
      {
        ChangeState(LOTTERY_INIT);
      }
      break;
  }
}
