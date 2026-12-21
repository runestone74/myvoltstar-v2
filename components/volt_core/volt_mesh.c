#include "volt_mesh.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static bool const_time_eq(const char *a, const char *b)
{
    size_t la = strlen(a);
    size_t lb = strlen(b);
    size_t max_l = la > lb ? la : lb;
    unsigned char diff = (unsigned char)(la ^ lb);
    for (size_t i = 0; i < max_l; i++) {
        unsigned char ca = (i < la) ? (unsigned char)a[i] : 0;
        unsigned char cb = (i < lb) ? (unsigned char)b[i] : 0;
        diff |= (unsigned char)(ca ^ cb);
    }
    return diff == 0;
}

size_t volt_mesh_format_status(const volt_mesh_status_t *st, char *out, size_t cap)
{
    if (!st || !out || cap == 0) return 0;

    char soc_s[8], v12_s[12], chg_s[4], pre_s[4];
    if (st->soc_pct >= 0 && st->soc_pct <= 100) snprintf(soc_s, sizeof(soc_s), "%d", st->soc_pct);
    else snprintf(soc_s, sizeof(soc_s), "?");

    if (st->v12_mv >= 0) snprintf(v12_s, sizeof(v12_s), "%d", st->v12_mv);
    else snprintf(v12_s, sizeof(v12_s), "?");

    if (st->charging == 0 || st->charging == 1) snprintf(chg_s, sizeof(chg_s), "%d", st->charging);
    else snprintf(chg_s, sizeof(chg_s), "?");

    if (st->precond == 0 || st->precond == 1) snprintf(pre_s, sizeof(pre_s), "%d", st->precond);
    else snprintf(pre_s, sizeof(pre_s), "?");

    char door_c = (st->door == 'L' || st->door == 'U') ? st->door : '?';
    int n = snprintf(out, cap, "VOLT S soc=%s v12=%s chg=%s door=%c pre=%s bus=%s",
                     soc_s, v12_s, chg_s, door_c, pre_s, st->bus_ok ? "ok" : "err");
    if (n < 0 || (size_t)n >= cap) return 0;
    return (size_t)n;
}

static const char *skip_ws(const char *p)
{
    while (*p && isspace((unsigned char)*p)) p++;
    return p;
}

static size_t read_token(const char **pp, char *buf, size_t cap)
{
    const char *p = skip_ws(*pp);
    size_t i = 0;
    while (*p && !isspace((unsigned char)*p)) {
        if (i + 1 < cap) buf[i++] = *p;
        p++;
    }
    if (cap > 0) buf[i] = '\0';
    *pp = p;
    return i;
}

volt_mesh_err_t volt_mesh_parse_command(const char *line, const char *expected_pin,
                                        volt_mesh_cmd_t *out)
{
    if (!line || !out) return VOLT_MESH_IGNORED;
    memset(out, 0, sizeof(*out));
    out->cmd = VOLT_CMD_NONE;

    const char *p = skip_ws(line);
    const char *marker = strstr(p, "VOLT C");
    if (!marker) return VOLT_MESH_IGNORED;
    if (marker != p) {
        const char *q = marker;
        while (q > p && isspace((unsigned char)q[-1])) q--;
        if (q == p || q[-1] != ':') return VOLT_MESH_IGNORED;
    }

    p = marker + 6;
    if (*p && !isspace((unsigned char)*p)) return VOLT_MESH_IGNORED;

    char tok1[32] = {0};
    char tok2[32] = {0};
    read_token(&p, tok1, sizeof(tok1));
    read_token(&p, tok2, sizeof(tok2));

    const char *provided_pin = "";
    const char *cmd_tok = "";

    if (strncmp(tok1, "pin=", 4) == 0) {
        provided_pin = tok1 + 4;
        cmd_tok = tok2;
    } else {
        cmd_tok = tok1;
    }

    if (expected_pin && expected_pin[0] != '\0') {
        if (!provided_pin[0] || !const_time_eq(provided_pin, expected_pin)) {
            snprintf(out->raw_cmd, sizeof(out->raw_cmd), "%.15s", cmd_tok[0] ? cmd_tok : "auth");
            return VOLT_MESH_ERR_PIN;
        }
    }

    if (!cmd_tok[0]) {
        snprintf(out->raw_cmd, sizeof(out->raw_cmd), "empty");
        return VOLT_MESH_ERR_CMD;
    }

    snprintf(out->raw_cmd, sizeof(out->raw_cmd), "%.15s", cmd_tok);
    out->cmd = volt_cmd_parse(cmd_tok);
    if (out->cmd == VOLT_CMD_NONE) return VOLT_MESH_ERR_CMD;
    return VOLT_MESH_OK;
}

size_t volt_mesh_format_ack(const char *cmd_name, volt_mesh_err_t err, char *out, size_t cap)
{
    if (!out || cap == 0) return 0;
    const char *name = (cmd_name && cmd_name[0]) ? cmd_name : "cmd";
    int n = 0;
    switch (err) {
        case VOLT_MESH_OK:
            n = snprintf(out, cap, "VOLT A %s ok", name);
            break;
        case VOLT_MESH_ERR_PIN:
            n = snprintf(out, cap, "VOLT A %s err=pin", name);
            break;
        case VOLT_MESH_ERR_CMD:
            n = snprintf(out, cap, "VOLT A %s err=cmd", name);
            break;
        case VOLT_MESH_ERR_BUS:
            n = snprintf(out, cap, "VOLT A %s err=bus", name);
            break;
        case VOLT_MESH_ERR_BUSY:
            n = snprintf(out, cap, "VOLT A %s err=busy", name);
            break;
        default:
            return 0;
    }
    if (n < 0 || (size_t)n >= cap) return 0;
    return (size_t)n;
}
