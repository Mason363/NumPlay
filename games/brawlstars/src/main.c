#include <eadk.h>
#include "../../common/epsilon_app.h"
#include "plat.h"
#include "ui.h"

#ifndef NP_PORT /* (another target: platform/port.mk names the app) */
const char eadk_app_name[] __attribute__((section(".rodata.eadk_app_name"))) = "Brawl Stars";
const uint32_t eadk_api_level __attribute__((section(".rodata.eadk_api_level"))) = 0;
#endif

uint32_t perf_frames __attribute__((used));
uint32_t perf_max __attribute__((used));
uint32_t perf_slow __attribute__((used));

int main(void) {
  np_app_begin();
  ui_init();
  for (;;) {
    uint32_t t0 = plat_millis();
    if (!ui_step()) break;
    uint32_t dt = plat_millis() - t0;
    if (dt > perf_max && perf_frames > 30) perf_max = dt;
    if (dt > 33) perf_slow++;
    perf_frames++;
  }
  return np_app_end();
}
