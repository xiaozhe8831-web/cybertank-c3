#pragma once

#include "types.h"

class StorageManager {
public:
  void load(AppConfig& cfg);
  void save(const AppConfig& cfg);
};
