#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "volt_gmlan.h"
#include "volt_mesh.h"
#include "volt_mqtt.h"
#include "volt_power.h"

static int s_tests = 0;

#define CHECK(expr) do { \
    s_tests++; \
    if (!(expr)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); \
        return 1; \
    } \
} while (0)

static int test_gmlan_commands_and_modes(void)
{
    CHECK(volt_cmd_parse("lock") == VOLT_CMD_LOCK);
    CHECK(volt_cmd_parse("UNLOCK") == VOLT_CMD_UNLOCK);
    CHECK(volt_cmd_parse("Driver") == VOLT_CMD_DRIVER);
    CHECK(volt_cmd_parse("hatch") == VOLT_CMD_HATCH);
    CHECK(volt_cmd_parse("precond") == VOLT_CMD_PRECOND);
    CHECK(volt_cmd_parse("stop") == VOLT_CMD_STOP);
    CHECK(volt_cmd_parse("status") == VOLT_CMD_STATUS);
    CHECK(volt_cmd_parse("sleep") == VOLT_CMD_SLEEP);
    CHECK(volt_cmd_parse("bogus") == VOLT_CMD_NONE);
    CHECK(volt_cmd_parse(NULL) == VOLT_CMD_NONE);

    CHECK(strcmp(volt_cmd_name(VOLT_CMD_PRECOND), "precond") == 0);
    CHECK(strcmp(volt_cmd_name(VOLT_CMD_NONE), "unknown") == 0);
    CHECK(volt_cmd_is_vehicle_action(VOLT_CMD_LOCK));
    CHECK(volt_cmd_is_vehicle_action(VOLT_CMD_PRECOND));
    CHECK(!volt_cmd_is_vehicle_action(VOLT_CMD_STATUS));
    CHECK(!volt_cmd_is_vehicle_action(VOLT_CMD_SLEEP));

    /* NCV7356 / TH8056 datasheet truth table */
    int m0 = -1, m1 = -1;
    volt_swcan_mode_pins(VOLT_SWCAN_SLEEP, &m0, &m1);     CHECK(m0 == 0 && m1 == 0);
    volt_swcan_mode_pins(VOLT_SWCAN_HIGHSPEED, &m0, &m1); CHECK(m0 == 1 && m1 == 0);
    volt_swcan_mode_pins(VOLT_SWCAN_HVWU, &m0, &m1);      CHECK(m0 == 0 && m1 == 1);
    volt_swcan_mode_pins(VOLT_SWCAN_NORMAL, &m0, &m1);    CHECK(m0 == 1 && m1 == 1);
    return 0;
}

static int test_gmlan_wakeup_and_actions(void)
{
    volt_can_frame_t wu[VOLT_GMLAN_WAKEUP_MAX];
    CHECK(volt_gmlan_build_wakeup(wu, 4) == 0);
    size_t n = volt_gmlan_build_wakeup(wu, VOLT_GMLAN_WAKEUP_MAX);
    CHECK(n == 16);
    CHECK(wu[0].mode == VOLT_SWCAN_HVWU && wu[0].id == 0x100u && !wu[0].extd && wu[0].dlc == 8);
    CHECK(wu[0].data[0] == 0x00 && wu[0].data[1] == 0x00);
    CHECK(wu[2].id == 0x620u && wu[2].data[0] == 0x01 && wu[2].data[1] == 0xFF && wu[2].data[6] == 0x00);
    CHECK(wu[3].id == 0x620u);
    CHECK(wu[4].id == 0x621u && wu[6].id == 0x622u);
    CHECK(wu[8].id == 0x100u);
    CHECK(wu[9].id == 0x627u && wu[11].id == 0x62Cu && wu[13].id == 0x62Du);
    CHECK(wu[15].id == 0x100u);

    volt_can_frame_t act[VOLT_GMLAN_ACTION_MAX];
    CHECK(volt_gmlan_build_action(VOLT_CMD_LOCK, act, 4) == 1);
    CHECK(act[0].mode == VOLT_SWCAN_NORMAL && act[0].extd && act[0].id == 0x1024E097u && act[0].dlc == 3);
    CHECK(act[0].data[0] == 0x00 && act[0].data[1] == 0x01 && act[0].data[2] == 0xFF);

    CHECK(volt_gmlan_build_action(VOLT_CMD_UNLOCK, act, 4) == 1);
    CHECK(act[0].data[0] == 0x00 && act[0].data[1] == 0x03 && act[0].data[2] == 0xFF);

    CHECK(volt_gmlan_build_action(VOLT_CMD_DRIVER, act, 4) == 1);
    CHECK(act[0].data[0] == 0x00 && act[0].data[1] == 0x02 && act[0].data[2] == 0xFF);

    CHECK(volt_gmlan_build_action(VOLT_CMD_HATCH, act, 4) == 1);
    CHECK(act[0].data[0] == 0x02 && act[0].data[1] == 0x00 && act[0].data[2] == 0xFF);

    CHECK(volt_gmlan_build_action(VOLT_CMD_STOP, act, 4) == 1);
    CHECK(act[0].data[0] == 0x40 && act[0].data[1] == 0x01 && act[0].data[2] == 0xFF);

    CHECK(volt_gmlan_build_action(VOLT_CMD_PRECOND, act, 2) == 0);
    CHECK(volt_gmlan_build_action(VOLT_CMD_PRECOND, act, 4) == 3);
    CHECK(act[0].data[0] == 0x00 && act[0].data[1] == 0x01 && act[0].delay_after_ms == 500);
    CHECK(act[1].data[0] == 0x80 && act[1].data[1] == 0x01 && act[1].delay_after_ms == 1000);
    CHECK(act[2].data[0] == 0x00 && act[2].data[1] == 0x00 && act[2].data[2] == 0xFF);

    CHECK(volt_gmlan_build_action(VOLT_CMD_STATUS, act, 4) == 0);
    return 0;
}

static int test_stn_and_hscan(void)
{
    volt_stn_step_t steps[40];
    size_t n = volt_stn_build_command(VOLT_CMD_LOCK, steps, 40);
    CHECK(n == 35);
    CHECK(strcmp(steps[0].cmd, "ATZ") == 0 && steps[0].delay_after_ms == 3000);
    CHECK(strcmp(steps[4].cmd, "STP61") == 0);
    CHECK(strcmp(steps[5].cmd, "STCSWM2") == 0);
    CHECK(strcmp(steps[31].cmd, "STCSWM3") == 0);
    CHECK(strcmp(steps[32].cmd, "STP62") == 0);
    CHECK(strcmp(steps[33].cmd, "ATSH24E097") == 0);
    CHECK(strcmp(steps[34].cmd, "0001FF") == 0);

    size_t np = volt_stn_build_command(VOLT_CMD_PRECOND, steps, 40);
    CHECK(np == 37);
    CHECK(strcmp(steps[34].cmd, "0001FF") == 0 && steps[34].delay_after_ms == 500);
    CHECK(strcmp(steps[35].cmd, "8001FF") == 0 && steps[35].delay_after_ms == 1000);
    CHECK(strcmp(steps[36].cmd, "0000FF") == 0);
    CHECK(volt_stn_build_command(VOLT_CMD_STATUS, steps, 40) == 0);
    CHECK(volt_stn_build_command(VOLT_CMD_LOCK, steps, 10) == 0);

    CHECK(volt_stn_parse_response("OK\r\n>") == VOLT_STN_OK);
    CHECK(volt_stn_parse_response(">") == VOLT_STN_PROMPT);
    CHECK(volt_stn_parse_response("NO DATA\r\n>") == VOLT_STN_NO_DATA);
    CHECK(volt_stn_parse_response("CAN ERROR\r\n>") == VOLT_STN_BUS_ERROR);
    CHECK(volt_stn_parse_response("?\r\n>") == VOLT_STN_BUS_ERROR);

    int mv = 0;
    CHECK(volt_stn_parse_atrv_mv("12.6V\r\n>", &mv) && mv == 12600);
    CHECK(volt_stn_parse_atrv_mv("14.25V", &mv) && mv == 14250);
    CHECK(!volt_stn_parse_atrv_mv("NO DATA", &mv));
    CHECK(!volt_stn_parse_atrv_mv("2.1V", &mv));

    /* Optional unverified UDS SoC parser */
    const uint8_t soc_ok[8] = {0x04, 0x62, 0x83, 0x34, 0x80, 0x00, 0x00, 0x00};
    int soc = -1;
    CHECK(volt_hscan_parse_soc_uds_unverified(soc_ok, 8, &soc) && soc == 50);
    const uint8_t soc_bad[8] = {0x04, 0x7F, 0x22, 0x31, 0x00, 0x00, 0x00, 0x00};
    CHECK(!volt_hscan_parse_soc_uds_unverified(soc_bad, 8, &soc));
    return 0;
}

static int test_mesh_protocol(void)
{
    char buf[VOLT_MESH_MAX_LINE];
    volt_mesh_status_t st = {
        .soc_pct = 82, .v12_mv = 12640, .charging = 1, .door = 'L', .precond = 0, .bus_ok = true
    };
    size_t n = volt_mesh_format_status(&st, buf, sizeof(buf));
    CHECK(n > 0 && n < VOLT_MESH_MAX_LINE);
    CHECK(strcmp(buf, "VOLT S soc=82 v12=12640 chg=1 door=L pre=0 bus=ok") == 0);

    volt_mesh_status_t unk = {
        .soc_pct = -1, .v12_mv = 12100, .charging = -1, .door = '?', .precond = -1, .bus_ok = false
    };
    n = volt_mesh_format_status(&unk, buf, sizeof(buf));
    CHECK(n > 0 && strcmp(buf, "VOLT S soc=? v12=12100 chg=? door=? pre=? bus=err") == 0);

    volt_mesh_cmd_t cmd;
    /* Without PIN */
    CHECK(volt_mesh_parse_command("VOLT C lock", "", &cmd) == VOLT_MESH_OK);
    CHECK(cmd.cmd == VOLT_CMD_LOCK);
    /* With sender prefix + PIN */
    CHECK(volt_mesh_parse_command("N0CALL-9: VOLT C pin=4821 precond", "4821", &cmd) == VOLT_MESH_OK);
    CHECK(cmd.cmd == VOLT_CMD_PRECOND);
    CHECK(volt_mesh_parse_command("!a1b2c3d4: VOLT C pin=4821 hatch", "4821", &cmd) == VOLT_MESH_OK);
    CHECK(cmd.cmd == VOLT_CMD_HATCH);
    /* PIN checked BEFORE command name */
    CHECK(volt_mesh_parse_command("N0CALL-9: VOLT C pin=0000 bogus", "4821", &cmd) == VOLT_MESH_ERR_PIN);
    CHECK(volt_mesh_parse_command("VOLT C lock", "4821", &cmd) == VOLT_MESH_ERR_PIN);
    /* Valid PIN + unknown command */
    CHECK(volt_mesh_parse_command("VOLT C pin=4821 honk", "4821", &cmd) == VOLT_MESH_ERR_CMD);
    /* Unrelated chatter ignored */
    CHECK(volt_mesh_parse_command("N0CALL-9: hello mesh", "4821", &cmd) == VOLT_MESH_IGNORED);
    CHECK(volt_mesh_parse_command("VOLT S soc=80", "4821", &cmd) == VOLT_MESH_IGNORED);
    CHECK(volt_mesh_parse_command("fake VOLT C lock", "", &cmd) == VOLT_MESH_IGNORED);

    /* Acks */
    CHECK(volt_mesh_format_ack("precond", VOLT_MESH_OK, buf, sizeof(buf)) > 0);
    CHECK(strcmp(buf, "VOLT A precond ok") == 0);
    CHECK(volt_mesh_format_ack("lock", VOLT_MESH_ERR_PIN, buf, sizeof(buf)) > 0);
    CHECK(strcmp(buf, "VOLT A lock err=pin") == 0);
    CHECK(volt_mesh_format_ack("lock", VOLT_MESH_ERR_BUS, buf, sizeof(buf)) > 0);
    CHECK(strcmp(buf, "VOLT A lock err=bus") == 0);
    return 0;
}

static int test_mqtt_and_ha_discovery(void)
{
    CHECK(volt_mqtt_valid_device_id("volt-01"));
    CHECK(volt_mqtt_valid_device_id("ampera_gen1"));
    CHECK(!volt_mqtt_valid_device_id(""));
    CHECK(!volt_mqtt_valid_device_id("bad/topic"));
    CHECK(!volt_mqtt_valid_device_id("bad space"));

    char topic[128], payload[768];
    CHECK(volt_mqtt_topic("volt-01", "state", topic, sizeof(topic)) > 0);
    CHECK(strcmp(topic, "myvoltstar/volt-01/state") == 0);

    size_t count = 0;
    const volt_ha_entity_t *ents = volt_mqtt_ha_entities(&count);
    CHECK(count == 12);
    for (size_t i = 0; i < count; i++) {
        CHECK(volt_mqtt_ha_discovery_topic("volt-01", &ents[i], topic, sizeof(topic)) > 0);
        CHECK(volt_mqtt_ha_discovery_payload("volt-01", "2.0.0", &ents[i], payload, sizeof(payload)) > 0);
        CHECK(strstr(payload, "\"myvoltstar_volt-01\"") != NULL);
        CHECK(strstr(payload, "\"avty_t\":\"myvoltstar/volt-01/availability\"") != NULL);
    }

    volt_mqtt_state_t st = {
        .v12_mv = 12650, .soc_pct = -1, .charging = -1, .door = 'L', .precond = 0,
        .bus_ok = true, .last_cmd = "lock", .transport = "lte_mqtt", .rssi_dbm = -79
    };
    CHECK(volt_mqtt_format_state_json(&st, payload, sizeof(payload)) > 0);
    CHECK(strstr(payload, "\"v12_mv\":12650") != NULL);
    CHECK(strstr(payload, "\"v12_v\":12.65") != NULL);
    CHECK(strstr(payload, "\"soc_pct\":null") != NULL);
    CHECK(strstr(payload, "\"doors\":\"locked\"") != NULL);
    CHECK(strstr(payload, "\"bus\":\"ok\"") != NULL);
    return 0;
}

static int test_power_guard(void)
{
    /* 47k / 10k divider -> 5700x1000 */
    CHECK(volt_power_adc_to_battery_mv(2211, 5700) == 12603);
    CHECK(volt_power_adc_to_battery_mv(2000, 5700) == 11400);
    CHECK(volt_power_adc_to_battery_mv(2000, 0) == 0);

    volt_power_cfg_t cfg = {.sleep_mv = 11800, .wake_mv = 12200};
    CHECK(volt_power_eval(-1, &cfg, false) == VOLT_POWER_UNKNOWN);
    CHECK(volt_power_eval(12500, &cfg, false) == VOLT_POWER_NORMAL);
    CHECK(volt_power_eval(11799, &cfg, false) == VOLT_POWER_LOW_SLEEP);
    /* Hysteresis band 11800..12199 stays in previous state */
    CHECK(volt_power_eval(12000, &cfg, false) == VOLT_POWER_NORMAL);
    CHECK(volt_power_eval(12000, &cfg, true) == VOLT_POWER_LOW_SLEEP);
    CHECK(volt_power_eval(12200, &cfg, true) == VOLT_POWER_NORMAL);
    return 0;
}

int main(void)
{
    if (test_gmlan_commands_and_modes()) return 1;
    if (test_gmlan_wakeup_and_actions()) return 1;
    if (test_stn_and_hscan()) return 1;
    if (test_mesh_protocol()) return 1;
    if (test_mqtt_and_ha_discovery()) return 1;
    if (test_power_guard()) return 1;
    printf("PASS: %d host unit checks passed.\n", s_tests);
    return 0;
}
