# Changelog

All notable customer-facing firmware changes for UltimateSensor are tracked in this file.

This changelog starts on 2026-05-06. Earlier firmware versions existed before that date, but they were not tracked in a customer-facing changelog.

## [Unreleased]

- Add customer-facing firmware notes here before merging a PR.

## [UltimateSensor V2 1.27] - 2027-01-01

- Run the hardware self-test from a compatible USB installer after flashing or on request. Normal reboots and over-the-air updates do not start a self-test.
- Check the speaker and microphone together with two short tones. If audio is muted, disabled or busy, retry when the audio path is available.
- On Complete models, see SPS30 detection and the first fresh particle reading while verification continues. The check can finish as soon as the sensor has started and enough valid samples are available.
- Leave the front light check to the user. For the PIR check, let the sensor settle and then move in front of it.

Choose the V2 profile that matches your network connection, radar module, Basic or Complete hardware and local or Cloud setup. USB installation can erase saved settings. Use a compatible installer to request the test, even if the device already runs 1.27.

## [UltimateSensor V2 1.26] - 2026-12-29

- Set automatic self-calibration (ASC), its target and the manual calibration reference separately in Home Assistant. The sensor reports its ASC status and the result of a manual request. Settings survive a reboot.
- Use the existing manual calibration button only at a known CO₂ concentration. The driver requires more than three minutes of stable readings and checks the sensor settings before sending the command. An uncertain result is reported without automatically repeating the command.
- Keep existing measurement names, pressure compensation, the 30-second measurement interval and the 420 ppm default manual reference. V2 retains its 10.2 °C sensor offset and the manual button remains disabled by default.

Use the V2 profile matching your device. If you have customized the ESPHome configuration, review the [SCD41 migration notes](https://github.com/smarthomeshop/ultimatesensor/blob/ultimatesensor-v2-1.26/components/mini_scd41/README.md) before updating.

## [UltimateSensor V1 2.11] - 2026-12-29

- Set automatic self-calibration (ASC), its target and the manual calibration reference separately in Home Assistant. The sensor reports its ASC status and the result of a manual request. Settings survive a reboot.
- Use the existing manual calibration button only at a known CO₂ concentration. The driver requires more than three minutes of stable readings and checks the sensor settings before sending the command. An uncertain result is reported without automatically repeating the command.
- Keep existing measurement names, pressure compensation, the 30-second measurement interval and the 419 ppm default manual reference. V1 sets a 4.004 °C sensor offset so it can distinguish a factory reset during the calibration check.

Use the V1 profile matching your device. If you have customized the ESPHome configuration, review the [SCD41 migration notes](https://github.com/smarthomeshop/ultimatesensor/blob/ultimatesensor-v1-2.11/components/mini_scd41/README.md) before updating.

## [UltimateSensor V2 1.25] - 2026-12-28

- Keep manually selected light settings during the six-hour cloud refresh when the lighting configuration has not changed.
- Preserve the CO2 alert cooldown when unrelated settings change. A higher alert level still triggers an immediate warning.
- Leave the front light unchanged when voice settings refresh while the voice assistant is idle.


## [UltimateSensor V2 1.24] - 2026-12-05


- Added `Hey Jarvis` and `Hey Mycroft` as optional wake words for Home Assistant.
  Select up to two active wake words in the device settings and assign each an
  assistant. `Okay Nabu` remains the default on fresh installations.


## [UltimateSensor V1 2.10] - 2026-10-31


- Use `ultimatesensor` as both the fallback WiFi hotspot name and password. Device names and existing Home Assistant identities stay unchanged.


## [UltimateSensor V2 1.23] - 2026-10-31


- Use `ultimatesensor` as both the fallback WiFi hotspot name and password. Device names and existing Home Assistant identities stay unchanged.



## [UltimateSensor V1 2.9] - 2026-10-22

- Fixed the firmware failing to build on ESPHome 2026.10.
- Fixed the lux reading on the display showing a stray character.
- Updated the configuration for ESPHome 2026.10, removing deprecation
  warnings during the build. ESPHome 2026.10.0 or newer is now required.

## [UltimateSensor V2 1.22] - 2026-10-22

- Fixed the firmware failing to build on ESPHome 2026.10.
- Updated the configuration for ESPHome 2026.10, removing deprecation
  warnings during the build. ESPHome 2026.10.0 or newer is now required.

## [UltimateSensor V1 2.8] - 2026-10-17


- Keep humidity between 0 and 100% in cloud uploads, so a humidity offset no
  longer makes the cloud reject the whole reading.
- Stop reporting the last particulate matter values as fresh while the PM
  sensor is off or in quiet hours.


## [UltimateSensor V2 1.21] - 2026-10-17


- Keep humidity between 0 and 100% in cloud uploads, so a humidity offset no
  longer makes the cloud reject the whole reading.
- Stop reporting the last particulate matter values as fresh while the PM
  sensor is off or in quiet hours.
- Send presence zone counts to the cloud on LD2460 variants.


## [UltimateSensor V2 1.20] - 2026-10-15


- Fixed local Home Assistant wake-word detection only responding to the first
  command after a restart. Detection now resumes after the complete spoken
  response, including long answers, without toggling Use Wake Word.
- Pending wake-word restarts are cancelled when detection is disabled or Home
  Assistant disconnects. The voice phase returns to idle when listening resumes.


## [UltimateSensor V1 2.7] - 2026-10-12


- Pinned the shared LD2450 radar packages to stable release `v1.0.0`, making
  firmware builds reproducible while including mirror-reflection protection.


## [UltimateSensor V2 1.19] - 2026-10-12


- Pinned the standard LD2450 firmware to stable package release `v1.0.0`.
- Updated optional LD2460 upgrade firmware to `v0.4.0`, with reliable setting
  readback, detection-sector controls and reflection-safe people counting.


## [UltimateSensor V2 1.18] - 2026-09-18


- The post-flash PIR test now checks for a real idle-to-motion transition and
  reports whether motion was detected instead of always skipping this test.
  Move in front of the PIR during the hardware test after the device restarts.



## [UltimateSensor V2 1.17] - 2026-09-18


- Fixed the web installer's hardware test incorrectly reporting that the
  firmware did not start the test. The complete test list now fits in the
  serial log buffer for every V2 firmware variant.


## [UltimateSensor V1 2.6] - 2026-08-07


- Fixed Complete firmware particulate matter measurements remaining unavailable
  after the SPS30 quiet-hours update.
- SPS30 quiet hours now start or stop the sensor only when the configured mode
  actually changes.


## [UltimateSensor V2 1.16] - 2026-08-07


- Fixed Complete firmware particulate matter measurements remaining unavailable
  after the SPS30 quiet-hours update.
- SPS30 quiet hours now start or stop the sensor only when the configured mode
  actually changes.


## [UltimateSensor V2 1.15] - 2026-08-07


- Improved Cloud Voice speech detection in rooms with varying background
  noise, with faster handling after the user finishes speaking.
- Added a clear spoken message when the Cloud Voice usage limit has been
  reached instead of showing only an error light.
- Improved Cloud Voice timing diagnostics and response reliability.
- Fixed LD2460 startup configuration being skipped once target reports had
  already started, which left the installation-mode entity `unknown` after a
  reboot.
- LD2460 upgrade firmware now verifies wall/side mode and exposes the saved
  radar installation height and angle for adjustment and readback.
- Added a dedicated LD2460 orientation and calibration guide, including
  reflective-surface and duplicate-target troubleshooting.


## [UltimateSensor V1 2.5] - 2026-08-06


- Added optional SPS30 quiet hours with saved start and end hours. During the
  configured period the particulate matter sensor stops its fan and laser,
  then automatically resumes normal measurements afterwards.
- Added Home Assistant and device web-interface controls for the quiet-hours
  schedule, plus an active-status entity.
- SmartHomeShop App cloud firmware can receive and acknowledge the same SPS30
  quiet-hours settings while remaining compatible with older app versions.


## [UltimateSensor V2 1.14] - 2026-08-06


- Added optional SPS30 quiet hours with saved start and end hours. During the
  configured period the particulate matter sensor stops its fan and laser,
  then automatically resumes normal measurements afterwards.
- Added Home Assistant and device web-interface controls for the quiet-hours
  schedule, plus an active-status entity.
- SmartHomeShop App cloud firmware can receive and acknowledge the same SPS30
  quiet-hours settings while remaining compatible with older app versions.


## [UltimateSensor V1 2.4] - 2026-08-05


- Added optional automatic LED lighting with a white motion light, a warm
  scheduled night light, and orange/red CO2 warning flashes.
- All automatic lighting features default to off, retain their settings after
  a restart, and can also be configured through the SmartHomeShop App when
  cloud firmware is installed.


## [UltimateSensor V2 1.13] - 2026-08-05


- SmartHomeShop App cloud firmware now also exposes the automatic motion
  light, night light and CO2 warning settings to Home Assistant and the local
  device web interface.


## [UltimateSensor V2 1.12] - 2026-08-05


- Fixed SCD41 temperature and humidity correction so the built-in sensor
  compensation is no longer also added to the published measurements.
- Added saved Temperature Offset and Humidity Offset controls for per-device
  fine-tuning in Home Assistant and the device web interface.


## [UltimateSensor V2 1.11] - 2026-08-04


- Added guided post-flash hardware checks for UltimateSensor V2
  through the SmartHomeShop website, including Wi-Fi, Ethernet, local, cloud,
  Basic, Complete, LD2450 and LD2460 variants.


## [UltimateSensor V1 2.3] - 2026-08-01


- Added explicit wall-mounting and radar-model metadata for Room Designer to
  UltimateSensor V1 LD2450 firmware.
- UltimateSensor V1 continues to use its factory LD2450 through the same shared
  tracking, polygon-zone and stale-target implementation as the other products.
- Static mounting metadata is published once during startup without periodic
  polling.


## [UltimateSensor V2 1.10] - 2026-08-01


- Added explicit wall-mounting and radar-model metadata for Room Designer to
  every UltimateSensor V2 LD2450/LD2460 firmware variant.
- Rebuilt UltimateSensor V2 against the current shared LD2450 and LD2460
  packages so every tracking variant exposes the same metadata contract.
- Static mounting metadata is published once during startup without periodic
  polling.


## [UltimateSensor V1 2.2] - 2026-07-31


- Standardized UltimateSensor V1 LD2450 tracking on the same shared package
  used by UltimateSensor Mini V1, Mini V2 and UltimateSensor V2.
- Fixed target coordinates, speed, angle, distance and resolution retaining
  stale values after an LD2450 target disappeared.
- Rebuilt every UltimateSensor V1 firmware variant with the shared LD2450
  tracking and stale-target fixes while retaining its normal room mounting
  profile.


## [UltimateSensor V2 1.9] - 2026-07-31


- Wi-Fi can now be configured directly in the browser immediately after a USB
  installation on UltimateSensor V2.


## [UltimateSensor V2 1.8] - 2026-07-31


- Fixed adopted ESPHome Dashboard configurations failing to compile when the
  boot sound or voice-not-configured audio file was not present next to the
  customer's YAML. Both files are now downloaded from the product repository
  while compiling and remain embedded in the firmware for fully local
  playback.


## [UltimateSensor V2 1.7] - 2026-07-30


- Calibration, tracking, lighting and other persisted settings are now written
  to flash within 10 seconds instead of the default one-minute delay, reducing
  the chance of recently changed settings being lost during a power
  interruption.


## [UltimateSensor V2 1.6] - 2026-07-30


- Added SmartHomeShop Cloud Voice to the V2 cloud firmware. Customers can now
  ask UltimateSensor spoken questions and hear answers without requiring Home
  Assistant.
- Added optional follow-up questions, adjustable speaker volume, and a speaker
  test from the SmartHomeShop App.
- Improved voice status lighting and spoken feedback when cloud voice is not
  ready.
- Added optional automatic front-LED lighting to UltimateSensor V2: a white
  motion light, warm scheduled night light, and orange/red CO2 warning flashes.
  All automatic lighting features default to off and retain their settings
  after a restart.
- Added SmartHomeShop App cloud configuration and acknowledgement support for
  UltimateSensor V2 LED lighting settings.




## [UltimateSensor V1 2.1] - 2026-07-30


- Tracking and other persisted settings are now written to flash within 10
  seconds instead of the default one-minute delay, reducing the chance of
  recently changed settings being lost during a power interruption.


## [UltimateSensor V1 2.0] - 2026-07-27


- Migrated every UltimateSensor V1 firmware variant from the Arduino framework
  to ESP-IDF and started the new 2.0 firmware line.
- Replaced the Arduino-only back-light driver with ESPHome's ESP-IDF RMT LED
  driver while retaining the existing Back Light entity, GPIO and LED color
  order.
- Firmware 2.0 requires one full installation through USB-C when upgrading
  from 1.13 or older. After that migration, future 2.x updates work through
  the normal OTA update entity again.


## [UltimateSensor V2 1.5] - 2026-07-27



- Updated UltimateSensor V2 for the production PCB: USB-C now connects directly to the ESP32-S3 for flashing and logs, while the front RGB LEDs and status LED use their new dedicated GPIO pins.


## [UltimateSensor V1 1.13] - 2026-07-25



- Internal change only: the UltimateSensor V1 firmware version is now defined in one place instead of in every variant file, so all V1 variants always report the same version. No change in device behavior.


## [UltimateSensor V1 1.12] - 2026-07-25



- Added the branded SmartHomeShop setup portal to all UltimateSensor V1 WiFi firmware variants: connecting to the fallback hotspot now opens a SmartHomeShop setup page to pick your WiFi network, choose the firmware variant and see next steps for Home Assistant or SmartHomeShop Cloud.

- Added a firmware variant selector to UltimateSensor V1, so you can switch between WiFi and Ethernet, Basic and Complete, and local or SmartHomeShop App (cloud) firmware from the device itself instead of reflashing over USB.


## [UltimateSensor V2 1.4] - 2026-07-24



- Added the branded SmartHomeShop setup portal to all UltimateSensor V2 WiFi firmware variants: connecting to the fallback hotspot now opens a SmartHomeShop setup page to pick your WiFi network, choose the firmware variant and see next steps for Home Assistant or SmartHomeShop Cloud.

- Added a firmware variant selector to UltimateSensor V2, so you can switch between WiFi and Ethernet, Basic and Complete, and local or SmartHomeShop App (cloud) firmware from the device itself instead of reflashing over USB.


## [UltimateSensor V1 1.11] - 2026-07-24


- Reworked UltimateSensor V1 and V2 LD2450 tracking to use the native ESPHome LD2450 component plus SmartHomeShop polygon zones, entry lines, people counting, and Home Assistant zone push actions.


## [UltimateSensor V2 1.3] - 2026-07-24


- Reworked UltimateSensor V1 and V2 LD2450 tracking to use the native ESPHome LD2450 component plus SmartHomeShop polygon zones, entry lines, people counting, and Home Assistant zone push actions.


## [UltimateSensor V1 1.10] - 2026-07-09


- Updated UltimateSensor V1 LAN8720 Ethernet clock configuration for ESPHome 2026.7 compatibility.
- Added faster cloud presence updates for occupancy and zone counts.
- Replaced the cloud firmware status LED behavior so cloud-only devices blink while offline and stay off once online.


## [UltimateSensor V2 1.2] - 2026-07-09


- Added UltimateSensor V2 boot sound and a three-LED left-to-right boot animation.
- Added faster cloud presence updates for occupancy and zone counts.
- Replaced the cloud firmware status LED behavior so cloud-only devices blink while offline and stay off once online.


## [UltimateSensor V1 1.9] - 2026-06-04


- Added SmartHomeShop App cloud firmware variants for UltimateSensor V1 WiFi and Ethernet Basic/Complete firmware.
- Added cloud payload IDs for VOC, NOx, and occupancy.
- Fixed GitHub Release note extraction so dated changelog headings publish the matching customer-facing notes.


## [UltimateSensor V2 1.1] - 2026-06-04


- Added SmartHomeShop App cloud firmware variants for UltimateSensor V2 WiFi, Ethernet, LD2450, and optional LD2460 firmware families.
- Added LD2450 zone target count IDs for V2 cloud zone sync.
- Fixed GitHub Release note extraction so dated changelog headings publish the matching customer-facing notes.


## [UltimateSensor V2 1.0] - 2026-05-31


- Added UltimateSensor V2 ESP32-S3 firmware variants for WiFi and W5500 Ethernet, with LD2412, LD2450, PIR, I2S microphone, speaker media player, and optional SPS30 particulate matter support.
- Split UltimateSensor V2 tracking radar support into standard LD2450 packages and optional LD2460 upgrade firmware variants.
- Documented that LD2412 should remain installed when customers replace the LD2450 module with the optional LD2460 upgrade.
- Added local wake-word and Home Assistant voice assistant support to UltimateSensor V2 firmware.


## [UltimateSensor V1 1.8] - 2026-05-06

### Added

- Added native LD2450 Bluetooth, restart, and factory-reset controls while preserving the existing target and zone entities.


## [UltimateSensor V1 1.7] - 2026-05-06

### Changed

- Aligned Complete variant SPS30 measurement behavior with UltimateSensor Mini, including 60-second default updates, SPS30 idle-cycle controls, and matching PM sensor IDs.

## [UltimateSensor V1 1.6] - 2026-05-06

### Changed

- CO2 ambient pressure compensation and manual calibration controls are now part of the shared base firmware for all variants.

## [UltimateSensor V1 1.5] - 2026-05-06

### Added

- Added automated firmware builds, GitHub Pages firmware manifests, GitHub Releases, and changelog validation for future releases.

### Changed

- Reworked the firmware repository into shared ESPHome packages so the WiFi/Ethernet and Basic/Complete variants stay easier to maintain consistently.

## [UltimateSensor V1 1.4] - 2026-05-06

### Added

- Customer-facing version history now lives in this repository.
- GitHub Releases will now be published for future firmware versions.
- Added a Home Assistant **LCD Display** switch to turn the OLED display on or off.
- Added a Home Assistant **PM Sensor** switch for Complete firmware variants.
- Added **Night Mode** for Complete firmware variants, turning off the OLED display and PM sensor together.

### Fixed

- PM sensor shutdown now uses the correct SPS30 stop-measurement action.

### Changed

- This file is now the public place for customer-facing firmware notes.
