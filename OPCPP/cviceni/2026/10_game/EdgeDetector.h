#pragma once

enum class PressState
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
            return (time - lastStateTime > 1500) ? PressState::LONG : PressState::SHORT;
          }

          lastStateTime = time;
        }
      }
    }

    return PressState::NONE;
  }
};