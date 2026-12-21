#include "volt_gmlan.h"

#include <ctype.h>
#include <string.h>

static bool eq_ci(const char *a, const char *b)
{
    if (!a || !b) return false;
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

const char *volt_cmd_name(volt_cmd_t cmd)
{
    switch (cmd) {
        case VOLT_CMD_LOCK:    return "lock";
        case VOLT_CMD_UNLOCK:  return "unlock";
        case VOLT_CMD_DRIVER:  return "driver";
        case VOLT_CMD_HATCH:   return "hatch";
        case VOLT_CMD_PRECOND: return "precond";
        case VOLT_CMD_STOP:    return "stop";
        case VOLT_CMD_STATUS:  return "status";
        case VOLT_CMD_SLEEP:   return "sleep";
        default:               return "unknown";
    }
}

volt_cmd_t volt_cmd_parse(const char *name)
{
    if (!name || !name[0]) return VOLT_CMD_NONE;
    if (eq_ci(name, "lock"))    return VOLT_CMD_LOCK;
    if (eq_ci(name, "unlock"))  return VOLT_CMD_UNLOCK;
    if (eq_ci(name, "driver"))  return VOLT_CMD_DRIVER;
    if (eq_ci(name, "hatch"))   return VOLT_CMD_HATCH;
    if (eq_ci(name, "precond")) return VOLT_CMD_PRECOND;
    if (eq_ci(name, "stop"))    return VOLT_CMD_STOP;
    if (eq_ci(name, "status"))  return VOLT_CMD_STATUS;
    if (eq_ci(name, "sleep"))   return VOLT_CMD_SLEEP;
    return VOLT_CMD_NONE;
}

bool volt_cmd_is_vehicle_action(volt_cmd_t cmd)
{
    switch (cmd) {
        case VOLT_CMD_LOCK:
        case VOLT_CMD_UNLOCK:
        case VOLT_CMD_DRIVER:
        case VOLT_CMD_HATCH:
        case VOLT_CMD_PRECOND:
        case VOLT_CMD_STOP:
            return true;
        default:
            return false;
    }
}

void volt_swcan_mode_pins(volt_swcan_mode_t mode, int *mode0_level, int *mode1_level)
{
    int m0 = 0, m1 = 0;
    switch (mode) {
        case VOLT_SWCAN_SLEEP:     m0 = 0; m1 = 0; break;
        case VOLT_SWCAN_HIGHSPEED: m0 = 1; m1 = 0; break;
        case VOLT_SWCAN_HVWU:      m0 = 0; m1 = 1; break;
        case VOLT_SWCAN_NORMAL:    m0 = 1; m1 = 1; break;
    }
    if (mode0_level) *mode0_level = m0;
    if (mode1_level) *mode1_level = m1;
}

static void set_wakeup_frame(volt_can_frame_t *f, uint32_t id, bool zero_payload)
{
    memset(f, 0, sizeof(*f));
    f->mode = VOLT_SWCAN_HVWU;
    f->id = id;
    f->extd = false;
    f->dlc = 8;
    f->delay_after_ms = 100;
    if (!zero_payload) {
        static const uint8_t wu[8] = {0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00};
        memcpy(f->data, wu, 8);
    }
}

size_t volt_gmlan_build_wakeup(volt_can_frame_t *out, size_t cap)
{
    if (!out || cap < VOLT_GMLAN_WAKEUP_MAX) return 0;
    size_t n = 0;
    set_wakeup_frame(&out[n++], VOLT_GMLAN_WAKEUP_ZERO, true);
    set_wakeup_frame(&out[n++], VOLT_GMLAN_WAKEUP_ZERO, true);

    static const uint32_t group1[3] = {0x620u, 0x621u, 0x622u};
    for (size_t i = 0; i < 3; i++) {
        set_wakeup_frame(&out[n++], group1[i], false);
        set_wakeup_frame(&out[n++], group1[i], false);
    }
    set_wakeup_frame(&out[n++], VOLT_GMLAN_WAKEUP_ZERO, true);

    static const uint32_t group2[3] = {0x627u, 0x62Cu, 0x62Du};
    for (size_t i = 0; i < 3; i++) {
        set_wakeup_frame(&out[n++], group2[i], false);
        set_wakeup_frame(&out[n++], group2[i], false);
    }
    set_wakeup_frame(&out[n++], VOLT_GMLAN_WAKEUP_ZERO, true);
    return n;
}

static void set_action_frame(volt_can_frame_t *f, uint8_t b0, uint8_t b1, uint8_t b2, uint16_t delay_ms)
{
    memset(f, 0, sizeof(*f));
    f->mode = VOLT_SWCAN_NORMAL;
    f->id = VOLT_GMLAN_CMD_ID;
    f->extd = true;
    f->dlc = 3;
    f->data[0] = b0;
    f->data[1] = b1;
    f->data[2] = b2;
    f->delay_after_ms = delay_ms;
}

size_t volt_gmlan_build_action(volt_cmd_t cmd, volt_can_frame_t *out, size_t cap)
{
    if (!out || cap == 0) return 0;
    switch (cmd) {
        case VOLT_CMD_LOCK:
            set_action_frame(&out[0], 0x00, 0x01, 0xFF, 100);
            return 1;
        case VOLT_CMD_UNLOCK:
            set_action_frame(&out[0], 0x00, 0x03, 0xFF, 100);
            return 1;
        case VOLT_CMD_DRIVER:
            set_action_frame(&out[0], 0x00, 0x02, 0xFF, 100);
            return 1;
        case VOLT_CMD_HATCH:
            set_action_frame(&out[0], 0x02, 0x00, 0xFF, 100);
            return 1;
        case VOLT_CMD_STOP:
            set_action_frame(&out[0], 0x40, 0x01, 0xFF, 100);
            return 1;
        case VOLT_CMD_PRECOND:
            if (cap < 3) return 0;
            /* Preconditioning requires: lock -> 500 ms -> start -> 1000 ms -> release */
            set_action_frame(&out[0], 0x00, 0x01, 0xFF, 500);
            set_action_frame(&out[1], 0x80, 0x01, 0xFF, 1000);
            set_action_frame(&out[2], 0x00, 0x00, 0xFF, 100);
            return 3;
        default:
            return 0;
    }
}

size_t volt_stn_build_command(volt_cmd_t cmd, volt_stn_step_t *out, size_t cap)
{
    if (!out || !volt_cmd_is_vehicle_action(cmd)) return 0;

    static const volt_stn_step_t wakeup_steps[] = {
        {"ATZ",              3000},
        {"ATE0",              100},
        {"ATH1",              100},
        {"ATCAF0",            100},
        {"STP61",             100},
        {"STCSWM2",           100},
        {"ATSH100",           100},
        {"0000000000000000",  100},
        {"0000000000000000",  100},
        {"ATSH620",           100},
        {"01FFFFFFFFFF0000",  100},
        {"01FFFFFFFFFF0000",  100},
        {"ATSH621",           100},
        {"01FFFFFFFFFF0000",  100},
        {"01FFFFFFFFFF0000",  100},
        {"ATSH622",           100},
        {"01FFFFFFFFFF0000",  100},
        {"01FFFFFFFFFF0000",  100},
        {"ATSH100",           100},
        {"0000000000000000",  100},
        {"ATSH627",           100},
        {"01FFFFFFFFFF0000",  100},
        {"01FFFFFFFFFF0000",  100},
        {"ATSH62C",           100},
        {"01FFFFFFFFFF0000",  100},
        {"01FFFFFFFFFF0000",  100},
        {"ATSH62D",           100},
        {"01FFFFFFFFFF0000",  100},
        {"01FFFFFFFFFF0000",  100},
        {"ATSH100",           100},
        {"0000000000000000",  100},
        {"STCSWM3",           100},
        {"STP62",             100},
        {"ATSH24E097",        100},
    };
    const size_t base_n = sizeof(wakeup_steps) / sizeof(wakeup_steps[0]);
    const size_t extra_n = (cmd == VOLT_CMD_PRECOND) ? 3u : 1u;
    if (cap < base_n + extra_n) return 0;

    memcpy(out, wakeup_steps, sizeof(wakeup_steps));
    size_t n = base_n;

    switch (cmd) {
        case VOLT_CMD_LOCK:
            out[n++] = (volt_stn_step_t){"0001FF", 100};
            break;
        case VOLT_CMD_UNLOCK:
            out[n++] = (volt_stn_step_t){"0003FF", 100};
            break;
        case VOLT_CMD_DRIVER:
            out[n++] = (volt_stn_step_t){"0002FF", 100};
            break;
        case VOLT_CMD_HATCH:
            out[n++] = (volt_stn_step_t){"0200FF", 100};
            break;
        case VOLT_CMD_STOP:
            out[n++] = (volt_stn_step_t){"4001FF", 100};
            break;
        case VOLT_CMD_PRECOND:
            out[n++] = (volt_stn_step_t){"0001FF", 500};
            out[n++] = (volt_stn_step_t){"8001FF", 1000};
            out[n++] = (volt_stn_step_t){"0000FF", 100};
            break;
        default:
            return 0;
    }
    return n;
}

volt_stn_resp_t volt_stn_parse_response(const char *resp)
{
    if (!resp || !resp[0]) return VOLT_STN_UNKNOWN;
    if (strstr(resp, "CAN ERROR") || strstr(resp, "BUS ERROR") ||
        strstr(resp, "UNABLE TO CONNECT") || strstr(resp, "ERROR") ||
        strstr(resp, "?")) {
        return VOLT_STN_BUS_ERROR;
    }
    if (strstr(resp, "NO DATA")) return VOLT_STN_NO_DATA;
    if (strstr(resp, "OK"))      return VOLT_STN_OK;
    if (strchr(resp, '>'))       return VOLT_STN_PROMPT;
    return VOLT_STN_UNKNOWN;
}

bool volt_stn_parse_atrv_mv(const char *resp, int *out_mv)
{
    if (!resp || !out_mv) return false;
    const char *p = resp;
    while (*p && !isdigit((unsigned char)*p)) p++;
    if (!*p) return false;

    int whole = 0;
    int digits = 0;
    while (isdigit((unsigned char)*p) && digits < 3) {
        whole = whole * 10 + (*p - '0');
        p++;
        digits++;
    }
    int frac_mv = 0;
    if (*p == '.') {
        p++;
        int scale = 100;
        while (isdigit((unsigned char)*p) && scale >= 1) {
            frac_mv += (*p - '0') * scale;
            scale /= 10;
            p++;
        }
    }
    int mv = whole * 1000 + frac_mv;
    if (mv < 5000 || mv > 20000) return false;
    *out_mv = mv;
    return true;
}

bool volt_hscan_parse_soc_uds_unverified(const uint8_t *data, uint8_t dlc, int *out_soc)
{
    if (!data || !out_soc || dlc < 5) return false;
    if (data[0] < 4 || data[1] != 0x62 || data[2] != 0x83 || data[3] != 0x34) return false;
    int pct = ((int)data[4] * 100 + 127) / 255;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    *out_soc = pct;
    return true;
}
