#pragma once

#include "DigitalInputPullup.h"
#include "EdgeDetector.h"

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

