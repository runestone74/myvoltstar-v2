#ifndef VOLT_GMLAN_H
#define VOLT_GMLAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * GMLAN Single-Wire CAN (SW-CAN, 33.333 kbps, OBD-II pin 1) arbitration ID
 * used for Chevrolet Volt / Opel Ampera Gen 1 remote body commands.
 * 29-bit extended CAN ID: 0x1024E097 (STN2120/1170 header: ATSH24E097 under STP62).
 */
#define VOLT_GMLAN_CMD_ID       0x1024E097u
#define VOLT_GMLAN_WAKEUP_ZERO  0x100u
#define VOLT_GMLAN_WAKEUP_MAX   16u
#define VOLT_GMLAN_ACTION_MAX   4u
#define VOLT_STN_STEPS_MAX      32u

typedef enum {
    VOLT_CMD_NONE = 0,
    VOLT_CMD_LOCK,
    VOLT_CMD_UNLOCK,
    VOLT_CMD_DRIVER,
    VOLT_CMD_HATCH,
    VOLT_CMD_PRECOND,
    VOLT_CMD_STOP,
    VOLT_CMD_STATUS,
    VOLT_CMD_SLEEP
} volt_cmd_t;

/**
 * NCV7356 / TH8056 Single-Wire CAN transceiver operating modes.
 * Datasheet truth table (MODE0, MODE1):
 *   L, L -> Sleep
 *   H, L -> High-Speed (83.3 kbps)
 *   L, H -> High-Voltage Wake-Up (HVWU, ~12 V dominant pulse)
 *   H, H -> Normal (33.333 kbps)
 */
typedef enum {
    VOLT_SWCAN_SLEEP = 0,
    VOLT_SWCAN_HIGHSPEED = 1,
    VOLT_SWCAN_HVWU = 2,
    VOLT_SWCAN_NORMAL = 3
} volt_swcan_mode_t;

typedef struct {
    volt_swcan_mode_t mode;
    uint32_t id;
    bool extd;
    uint8_t dlc;
    uint8_t data[8];
    uint16_t delay_after_ms;
} volt_can_frame_t;

typedef struct {
    const char *cmd;
    uint16_t delay_after_ms;
} volt_stn_step_t;

typedef enum {
    VOLT_STN_UNKNOWN = 0,
    VOLT_STN_OK,
    VOLT_STN_PROMPT,
    VOLT_STN_NO_DATA,
    VOLT_STN_BUS_ERROR
} volt_stn_resp_t;

/** Returns canonical lowercase command name or "unknown". */
const char *volt_cmd_name(volt_cmd_t cmd);

/** Parses command name (case-insensitive). Returns VOLT_CMD_NONE on unknown input. */
volt_cmd_t volt_cmd_parse(const char *name);

/** Returns true if command transmits GMLAN SW-CAN vehicle control frames. */
bool volt_cmd_is_vehicle_action(volt_cmd_t cmd);

/** Maps an NCV7356 / TH8056 mode enum to its (MODE0, MODE1) logic levels. */
void volt_swcan_mode_pins(volt_swcan_mode_t mode, int *mode0_level, int *mode1_level);

/**
 * Populates the 16-frame GMLAN SW-CAN High-Voltage Wake-Up (HVWU) sequence
 * (0x100 zero frames + 0x620, 0x621, 0x622, 0x627, 0x62C, 0x62D).
 * Returns number of frames written, or 0 if cap < VOLT_GMLAN_WAKEUP_MAX.
 */
size_t volt_gmlan_build_wakeup(volt_can_frame_t *out, size_t cap);

/**
 * Populates the Normal-mode 29-bit GMLAN action frame sequence for a vehicle command.
 * Returns number of frames written (1 for lock/unlock/driver/hatch/stop, 3 for precond),
 * or 0 on invalid command or insufficient capacity.
 */
size_t volt_gmlan_build_action(volt_cmd_t cmd, volt_can_frame_t *out, size_t cap);

/**
 * Builds the complete STN1170 / STN2120 UART AT/ST command sequence (init + HVWU
 * wakeup + Normal-mode action) for a vehicle command.
 * Returns number of steps written, or 0 on invalid command or insufficient capacity.
 */
size_t volt_stn_build_command(volt_cmd_t cmd, volt_stn_step_t *out, size_t cap);

/** Classifies a raw response line/buffer from an STN1170 / STN2120 chip. */
volt_stn_resp_t volt_stn_parse_response(const char *resp);

/**
 * Parses an STN/ELM "ATRV" response (e.g. "12.6V
>") into millivolts (12600).
 * Returns true on valid voltage between 5000 mV and 20000 mV.
 */
bool volt_stn_parse_atrv_mv(const char *resp, int *out_mv);

/**
 * Optional HS-CAN UDS HV-battery SoC parser (UNVERIFIED — requires bench/vehicle verification).
 * Expects single-frame ISO-TP positive response to ReadDataByIdentifier 0x22 0x83 0x34:
 *   [len>=4, 0x62, 0x83, 0x34, raw_soc, ...] where soc_pct = round(raw_soc * 100 / 255).
 * Returns true if the frame matches and *out_soc (0..100) was populated.
 */
bool volt_hscan_parse_soc_uds_unverified(const uint8_t *data, uint8_t dlc, int *out_soc);

#ifdef __cplusplus
}
#endif

#endif /* VOLT_GMLAN_H */
