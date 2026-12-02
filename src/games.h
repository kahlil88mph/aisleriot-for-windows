#pragma once
#include <memory>
#include <vector>

#include "game.h"

struct GameInfo {
  const wchar_t* name;
  std::unique_ptr<Game> (*make)();
};

const std::vector<GameInfo>& gameList();
