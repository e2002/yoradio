#include "../core/options.h"
#if DSP_MODEL==DSP_NV3041A
#include "dspcore.h"
#include "../core/config.h"

DspCore::DspCore(): Adafruit_NV3041A(QSPI_CS, QSPI_SCK, QSPI_D0, QSPI_D1,
                                     QSPI_D2, QSPI_D3, TFT_RST,
                                     QSPI_SPI_HOST) {}

void DspCore::initDisplay() {
  begin(QSPI_FREQ);
  cp437(true);
  invert();
  flip();
  setTextWrap(false);
  setTextSize(1);
  fillScreen(config.theme.background);
}

void DspCore::clearDsp(bool black){ fillScreen(black?0:config.theme.background); }
void DspCore::flip(){ setRotation(config.store.flipscreen?2:0); }
void DspCore::invert(){ invertDisplay(config.store.invertdisplay); }
void DspCore::sleep(void){ sendCommand(NV3041A_DISPOFF); delay(20); sendCommand(NV3041A_SLPIN); delay(NV3041A_SLPIN_DELAY); }
void DspCore::wake(void){ sendCommand(NV3041A_SLPOUT); delay(NV3041A_SLPOUT_DELAY); sendCommand(NV3041A_DISPON); delay(20); }

#endif
