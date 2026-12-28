// Host-only fixtures for test_cloud_light_refresh.py. No device or network calls.
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <map>
#include <string>
#include <type_traits>
using std::isnan;
#define id(x) x

struct { int status_code = 200; } reply, *response = &reply;
int body = 0;
uint32_t now_ms = 1000000;
uint32_t millis() { return now_ms; }
std::map<std::string, int> settings{
    {"configuration_version", 7}, {"led_enabled", 1},
    {"motion_light_enabled", 1}, {"motion_light_brightness", 45},
    {"night_light_enabled", 1}, {"night_light_brightness", 18},
    {"night_light_start_hour", 21}, {"night_light_end_hour", 6},
    {"co2_alert_enabled", 1}, {"co2_warning_ppm", 1000}, {"co2_critical_ppm", 1600},
    {"co2_alert_cooldown_minutes", 10}, {"speaker_volume", 40}, {"speaker_test_sequence", 0},
    {"cloud_voice_enabled", 1}, {"hands_free_follow_up_enabled", 0},
    {"follow_up_timeout_seconds", 5}, {"max_follow_up_turns", 1},
};
struct JsonObject {
    std::string key;
    JsonObject operator[](const char *name) const { return {name}; }
    bool isNull() const { return key != "configuration" && !settings.count(key); }
    template<class T> bool is() const { return !isNull(); }
    template<class T> T as() const {
        if constexpr (std::is_same_v<T, JsonObject>) return *this;
        else return settings.at(key);
    }
};
namespace json {
template<class F> bool parse_json(int, F handler) { return handler(JsonObject{}); }
}

struct Sensor {
    float state = 0;
    bool has_state() const { return true; }
} scd41_co2, pir_motion, ld2412_moving_target, tracking_motion, occupancy, use_wake_word;
struct Clock {
    int hour = 22, minute = 25, day_of_week = 2;
    Clock now() const { return *this; }
    bool is_valid() const { return true; }
} sntp_cloud_time;

int writes = 0, alerts = 0;
bool critical = false, powered = false, boot_animation_active = false;
float brightness = 0;
std::string effect = "none";
struct Call {
    bool on;
    float level = 0;
    std::string name = "none";
    void set_rgb(float, float, float) {}
    void set_save(bool) {}
    void set_brightness(float f) { level = f; }
    void set_effect(const char *s) { name = s; }
    void perform() { ++writes; powered = on; brightness = level; effect = name; }
};
struct {
    std::string get_effect_name() const { return effect; }
    Call turn_on() { return {true}; }
    Call turn_off() { return {false}; }
    void publish_state() { ++writes; }
} rgb_front_led;
struct { void execute(bool high) { ++alerts; critical = high; } } cloud_flash_co2_alert;
struct { void execute() { ++writes; } } cloud_render_light_mode;

int voice_assistant_phase = 1;
void voice_idle();
struct {
    bool enabled = true;
    std::string state_name() const { return enabled ? "idle" : "muted"; }
    void set_cloud_enabled(bool value) {
        if (enabled == value) return;
        enabled = value;
        voice_idle();
    }
    void clear_credentials() { set_cloud_enabled(false); }
    void set_speaker_volume(int) {}
    void set_follow_up_settings(bool, int, int) {}
} cloud_voice_client;

#ifdef HAS_LOCAL_SCHEDULE
#include "light_schedule.h"
namespace shs {
using StoredLocalLightLink = std::array<uint8_t, 23>;
struct Link {
    int level = 0;
    int brightness(uint32_t) const { return level; }
};
Link &local_light_link() { static Link link; return link; }
bool read_extra_light_windows(JsonObject, ExtraLightWindows &) { return true; }
void apply_local_light_link(const StoredLocalLightLink &) {}
}
#endif

#include "handlers.inc"

int failures = 0, checks = 0;
#define CHECK(test) do { ++checks; if (!(test)) { \
    ++failures; std::cerr << __LINE__ << " failed: " #test "\n"; } } while (false)

void refresh() {
    start_request();
    receive();
    CHECK(should_ack() && cloud_configuration_ack_applied && cloud_configuration_ack_error.empty());
    CHECK(cloud_configuration_ack_version == settings["configuration_version"]);
    CHECK(cloud_led_configuration_version == cloud_configuration_ack_version);
}
void expect_unchanged() {
    const auto previous = cloud_led_runtime_state;
    const auto last = cloud_last_co2_alert_ms;
    const auto severity = cloud_last_co2_alert_severity;
    const auto prior_effect = effect;
    const auto level = brightness;
    const auto on = powered;
    writes = alerts = 0;
    refresh();
    CHECK(cloud_led_runtime_state == previous);
    CHECK(cloud_last_co2_alert_ms == last && cloud_last_co2_alert_severity == severity);
    tick();
    tick();
    CHECK(writes == 0 && alerts == 0);
    CHECK(brightness == level && effect == prior_effect && powered == on);
}
int main() {
#ifdef HAS_LOCAL_SCHEDULE
    cloud_light_mode = -1;
#endif
    use_wake_word.state = 1;
    cloud_led_runtime_state = -1;
    refresh();
    tick();
    CHECK(writes == 0); // Not ready until the boot automation has run.
    cloud_led_automation_ready = true;
    tick();
    CHECK(cloud_led_runtime_state == 0 && !powered);
    ack_response();
    CHECK(cloud_configuration_boot_sync_done);
    expect_unchanged();

    powered = true;
    brightness = 0.63f;
    effect = "Slow Pulse";
    expect_unchanged();
    cloud_configuration_boot_sync_done = false;  // A reconnect repeats the GET.
    settings["configuration_version"]++;
    settings["speaker_volume"] = 64;
    settings["speaker_test_sequence"]++;
    settings["sps30_quiet_hours_enabled"] = 1;
    settings["sps30_quiet_start_hour"] = 23;
    settings["sps30_quiet_end_hour"] = 7;
    expect_unchanged();
    CHECK(cloud_speaker_volume == 64 && cloud_speaker_test_pending);
    CHECK(cloud_sps30_quiet_hours_enabled && cloud_sps30_quiet_start_hour == 23);
    reply.status_code = 500;
    ack_response();
    CHECK(!cloud_configuration_boot_sync_done);
    reply.status_code = 200;
    expect_unchanged();
    CHECK(!cloud_speaker_test_pending);
    ack_response();
    CHECK(cloud_configuration_boot_sync_done);

    settings["configuration_version"]++;
    expect_unchanged();  // A version-only update should still be acknowledged.

    // Updating voice settings also emits idle when no conversation took place.
    for (int enabled : {0, 1}) {
        powered = true;
        brightness = 0.63f;
        effect = "Slow Pulse";
        writes = 0;
        settings["cloud_voice_enabled"] = enabled;
        voice_response();
        tick();
        CHECK(voice_assistant_phase == (enabled ? 1 : 12));
        CHECK(writes == 0 && powered && effect == "Slow Pulse" && brightness == 0.63f);
    }
    for (int phase : {2, 3, 4, 11}) {
        voice_assistant_phase = phase;
        writes = 0;
        voice_idle();
        CHECK(writes == 1 && !powered && voice_assistant_phase == 1);
    }
    boot_animation_active = true;
    voice_assistant_phase = 11;
    writes = 0;
    voice_idle();
    CHECK(writes == 0);
    boot_animation_active = false;

    pir_motion.state = 1;
    tick();
    CHECK(powered && brightness == 0.45f);
    powered = false; // Manual off while the automation still remembers motion.
    expect_unchanged();
    settings["motion_light_brightness"] = 71; // A real change with the same version.
    refresh();
    tick();
    CHECK(powered && brightness == 0.71f);
    pir_motion.state = 0;
    occupancy.state = 1;
    tick();
    CHECK(powered && brightness == 0.18f);
    expect_unchanged();
    settings["night_light_brightness"] = 33;
    refresh();
    tick();
    CHECK(brightness == 0.33f);
    settings["led_enabled"] = 0;
    refresh();
    tick();
    CHECK(!powered);
    settings["led_enabled"] = 1;
    occupancy.state = 0;
    refresh();
    tick();

    // A repeat refresh must neither suppress escalation nor restart the cooldown.
    scd41_co2.state = 1200;
    alerts = 0;
    tick();
    CHECK(alerts == 1 && !critical);
    now_ms += 5000;
    expect_unchanged();
    settings["speaker_volume"]++;
    settings["configuration_version"]++;
    expect_unchanged();
    scd41_co2.state = 1750;
    tick();
    CHECK(alerts == 1 && critical);
    now_ms += 599999;
    expect_unchanged();
    ++now_ms;
    tick();
    CHECK(alerts == 1 && critical);
    const int prior_mode = cloud_led_runtime_state;
    settings["co2_critical_ppm"] = 2000;
    refresh();
    CHECK(cloud_led_runtime_state == prior_mode);
    CHECK(cloud_last_co2_alert_ms == 0 && cloud_last_co2_alert_severity == 0);
    alerts = 0;
    tick();
    CHECK(alerts == 1 && !critical);

    // A real motion setting edit must not acknowledge or restart a CO2 alert.
    const auto prior_alert = cloud_last_co2_alert_ms;
    settings["motion_light_enabled"] = 0;
    refresh();
    CHECK(cloud_last_co2_alert_ms == prior_alert && cloud_last_co2_alert_severity == 1);
    alerts = 0;
    tick();
    CHECK(alerts == 0);

    // Failed validation and HTTP errors leave applied state intact, then recover.
    const auto version = cloud_led_configuration_version;
    const auto last = cloud_last_co2_alert_ms;
    settings["configuration_version"]++;
    settings["co2_warning_ppm"] = 2500;
    cloud_configuration_boot_sync_done = false;
    start_request();
    receive();
    CHECK(should_ack() && !cloud_configuration_ack_applied && !cloud_configuration_ack_error.empty());
    ack_response();
    CHECK(!cloud_configuration_boot_sync_done && cloud_co2_warning_ppm == 1000);
    CHECK(cloud_led_configuration_version == version && cloud_last_co2_alert_ms == last);
    settings["co2_warning_ppm"] = 1000;
    reply.status_code = 500;
    start_request();
    receive();
    CHECK(!should_ack() && !cloud_configuration_ack_applied && !cloud_http_request_busy);
    reply.status_code = 200;
    settings.erase("night_light_brightness");
    start_request();
    receive();
    CHECK(should_ack() && !cloud_configuration_ack_applied && !cloud_configuration_ack_error.empty());
    CHECK(cloud_night_light_brightness == 33 && cloud_last_co2_alert_ms == last);
    settings["night_light_brightness"] = 33;
    expect_unchanged();
    ack_response();
    CHECK(cloud_configuration_boot_sync_done);

#ifdef HAS_LOCAL_SCHEDULE
    scd41_co2.state = 500;
    tick();
    settings["local_light_schedule_enabled"] = 1;
    settings["local_light_schedule_start_minute"] = 1200;
    settings["local_light_schedule_end_minute"] = 1380;
    settings["local_light_schedule_weekdays"] = 127;
    settings["local_light_schedule_brightness"] = 47;
    refresh();
    tick();
    CHECK(cloud_led_runtime_state == 8 && brightness == 0.47f);
    expect_unchanged();
    settings["local_light_schedule_brightness"] = 58;
    refresh();
    tick();
    CHECK(brightness == 0.58f);
    shs::local_light_link().level = 41;
    tick();
    CHECK(cloud_led_runtime_state == 9 && brightness == 0.41f);
    expect_unchanged();
    for (int mode : {0, 1}) {
        cloud_light_mode = mode;
        powered = mode;
        cloud_led_runtime_state = mode + 5;
        expect_unchanged();
    }
#endif
    std::cout << checks << " checks, " << failures << " failures\n";
    return failures != 0;
}
