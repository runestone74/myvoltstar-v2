#ifndef VOLT_MESH_H
#define VOLT_MESH_H

#include <stdbool.h>
#include <stddef.h>
#include "volt_gmlan.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Maximum single Meshtastic TEXTMSG line length (kept under 80 bytes for LoRa efficiency). */
#define VOLT_MESH_MAX_LINE 80u

typedef struct {
    int soc_pct;      /* 0..100, or <0 if unknown */
    int v12_mv;       /* 12 V battery millivolts, or <0 if unknown */
    int charging;     /* 0, 1, or <0 if unknown */
    char door;        /* 'L', 'U', or '?' */
    int precond;      /* 0, 1, or <0 if unknown */
    bool bus_ok;
} volt_mesh_status_t;

typedef enum {
    VOLT_MESH_OK = 0,
    VOLT_MESH_IGNORED,
    VOLT_MESH_ERR_PIN,
    VOLT_MESH_ERR_CMD,
    VOLT_MESH_ERR_BUS,
    VOLT_MESH_ERR_BUSY
} volt_mesh_err_t;

typedef struct {
    volt_cmd_t cmd;
    char raw_cmd[16];
} volt_mesh_cmd_t;

/**
 * Formats compact status line:
 *   VOLT S soc=<0-100|?> v12=<mV> chg=<0|1|?> door=<L|U|?> pre=<0|1|?> bus=<ok|err>
 * Returns bytes written (excluding NUL), or 0 on error.
 */
size_t volt_mesh_format_status(const volt_mesh_status_t *st, char *out, size_t cap);

/**
 * Parses an incoming Meshtastic TEXTMSG command line:
 *   [sender: ]VOLT C [pin=<pin>] <lock|unlock|driver|hatch|precond|stop|status|sleep>
 * PIN is checked (constant-time) BEFORE command name validation when expected_pin is non-empty.
 */
volt_mesh_err_t volt_mesh_parse_command(const char *line, const char *expected_pin,
                                        volt_mesh_cmd_t *out);

/**
 * Formats compact acknowledgement line:
 *   VOLT A <cmd> ok
 *   VOLT A <cmd> err=<pin|cmd|bus|busy>
 */
size_t volt_mesh_format_ack(const char *cmd_name, volt_mesh_err_t err, char *out, size_t cap);

#ifdef __cplusplus
}
#endif

#endif /* VOLT_MESH_H */
