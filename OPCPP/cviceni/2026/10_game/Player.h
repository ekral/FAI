#pragma once

template<int NAME_LEN>
struct Player
{
  int score;
  char name[NAME_LEN + 1];
  
  Player() : score(0)
  {
    clearName();
  }
  
  void clearName()
  {
    for(int i = 0; i < NAME_LEN; ++i) 
    {
      name[i] = 'A';
    }
    
    name[NAME_LEN] = '\0';
  }

  static constexpr int nameLength()
  {
    return NAME_LEN;
  }
};
