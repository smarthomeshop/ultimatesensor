# UltimateSensor SCD41 migration

Applies to UltimateSensor V1 firmware 2.11 and V2 firmware 1.26. Keep the profile for your generation, radar, connection and Basic or Complete sensor set. Both generations use the same local `mini_scd41` driver as UltimateSensor Mini. The component name reflects its origin. Keep the UltimateSensor profile and its own calibration defaults.

## Existing installations

The SCD41 retains the id `scd41` and the outputs `scd41_co2`, `scd41_temperature` and `scd41_humidity`. The output names, local display on V1, V2 temperature and humidity corrections, and 30-second low-power measurement interval are unchanged. The Home Assistant action `set_ambient_pressure` still takes the integer `pressure_mbar` in whole hPa (700–1200). Resend the current pressure after a reboot.

| Control | V1 | V2 |
|---|---|---|
| CO2 Automatic Self-Calibration | Enabled by default | Enabled by default |
| CO2 ASC Target | 400 ppm by default | 400 ppm by default |
| CO2 Calibration Reference | 419 ppm by default | 420 ppm by default |
| Manual button | CO2 manual calibration | CO2 Manual Calibration, disabled by default |

Automatic self-calibration (ASC) and manual calibration use separate settings. The switch and both numbers are restored from device preferences. **CO2 ASC Status** reports whether the sensor confirmed the mode and target. Some older sensors cannot read the target register. In that case the status distinguishes a confirmed mode from an unreadable target.

Use **CO2 Calibration Reference** only with an independently known CO₂ concentration. The defaults are starting values. Let the sensor run at its usual supply voltage in a stable, homogeneous environment. Check **CO2 Calibration Status** before pressing the button. The driver requires more than three minutes of stable readings, checks the sensor again before issuing the command and enforces a ten-minute cooldown after a calibration attempt. An early press is discarded. A missing reply yields `Result unconfirmed`. The driver recovers measurements without automatically repeating the calibration. Keep calibration out of startup, scheduled and retry automations.

## Custom ESPHome packages

- Keep `common/ultimate-co2.yaml` and `components/mini_scd41` at their repository paths. Only one driver may own address `0x62`. Remove duplicate `platform: scd4x` entries. Use `!extend scd41` to change a supported option. Keep `measurement_mode: low_power_periodic` and a polling interval of at least 30 seconds. An interval of 45 seconds is supported.
- Record previous overrides before migrating. Remove stock `automatic_self_calibration` and `automatic_self_calibration_target` entries and apply the desired mode and target (400–600 ppm) through the controls. Old hard-coded values are not imported. Replace stock `scd4x.perform_forced_calibration` actions with deliberate use of the existing button and reference control (400–2000 ppm).
- Keep the hardware temperature offset supplied by the profile. V1 now sets 4.004 °C (raw 1499). The old nominal 4 °C setting could produce the same register word as a factory reset. V2 retains 10.2 °C (raw 3819). The driver checks this volatile word and ASC mode before forced calibration. If a custom installation previously saved the exact same offset and mode to the sensor's EEPROM, those checks alone cannot distinguish a reset. After any suspected interruption, allow a fresh stable measurement window before calibrating. These profiles do not issue a persist-settings command to the SCD41.
- Review custom altitude, pressure-source, measurement mode and stock-driver actions separately. Validate your adopted configuration before installing it.

See the [Sensirion SCD4x datasheet](https://sensirion.com/media/documents/E0F04247/631EF271/CD_DS_SCD40_SCD41_Datasheet_D1.pdf) sections 3.6–3.9 for compensation, calibration and volatile settings.
