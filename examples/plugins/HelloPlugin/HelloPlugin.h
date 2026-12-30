#pragma once
#include "../../pluginsManager/pluginsManager.h"

class HelloPlugin : public Plugin {
 public:
  void on_setup() override;
  void on_start_play() override;
  void on_stop_play() override;
  void on_ticker() override;
};
