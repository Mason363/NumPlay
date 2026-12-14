#include "res.h"
#include "../../common/np_lz.h"

extern "C" const uint8_t apo_data[]; /* packed (tools/pack.py) */
extern "C" const uint8_t apo_data_end[];

/* unpacked into RAM the first time a blob is asked for */
static uint8_t data[APO_DATA_SIZE] __attribute__((aligned(4)));
static bool ready;

static inline uint32_t rd32(const uint8_t* p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static const uint8_t* all() {
    if (!ready) {
        np_lz_unpack(apo_data, (uint32_t)(apo_data_end - apo_data), data, sizeof data);
        ready = true;
    }
    return data;
}

const uint8_t* res(int id) {
    if (id < 0 || id >= R_COUNT)
        id = 0;
    return all() + rd32(all() + 8 + 8 * id);
}

int res_len(int id) {
    if (id < 0 || id >= R_COUNT)
        return 0;
    return (int)rd32(all() + 12 + 8 * id);
}
