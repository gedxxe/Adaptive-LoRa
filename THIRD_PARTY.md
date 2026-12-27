# Dependency and research-material policy

Adaptive-LoRa keeps dependency implementations outside the tracked project. PlatformIO downloads SDKs and RadioLib into ignored build/cache directories; no vendored SDK or full-text research paper is included.

| Dependency | Version | License/source |
|---|---|---|
| RadioLib | 7.8.1, `lib_deps` in `platformio.ini` | MIT, [upstream](https://github.com/jgromes/RadioLib/tree/7.8.1) |
| Arduino-ESP32 | 3.3.11, from the platform release | LGPL-2.1, [upstream](https://github.com/espressif/arduino-esp32) |
| ESP-IDF libraries | 5.5.5+sha.b774170ff46, prebuilt, from the platform release | Apache-2.0 for ESP-IDF, components keep their own terms, [upstream](https://github.com/espressif/esp-idf) |
| Mbed TLS | 3.6.6, from ESP-IDF. The native build fetches the same version. | Apache-2.0 OR GPL-2.0-or-later, [upstream](https://github.com/Mbed-TLS/mbedtls/blob/mbedtls-3.6.6/LICENSE) |
| Unity test framework | 2.6.1, `lib_deps` in `platformio.ini`, native tests only | MIT, [upstream](https://github.com/ThrowTheSwitch/Unity) |
| Python cryptography | 51.0.0, `tools/ci/requirements.in` | Apache-2.0 OR BSD-3-Clause, [upstream](https://github.com/pyca/cryptography/blob/main/LICENSE) |
| ESP-IDF NVS Partition Generator | 0.2.0, `tools/ci/requirements.in` | Apache-2.0, [package](https://pypi.org/project/esp-idf-nvs-partition-gen/0.2.0/) |

The image contains the runtime libraries of GCC, nothing else of these tools:

| Tool | Version | Role | Pinned by |
|---|---|---|---|
| PlatformIO Core | 6.2.0 | Build and test runner | `tools/ci/platformio.in` |
| pioarduino `platform-espressif32` | 55.03.311 | Platform, toolchains and Arduino core | Release URL in `platformio.ini` |
| Xtensa GCC | 14.2.0+20260121 | Firmware compiler | The platform release |
| esptool | 5.3.0 | Upload and NVS installation | The platform release |

Preserve upstream notices if dependency code is redistributed later. A build log mentioning a third-party component is not an included copy of that component. Cite papers using bibliographic metadata, DOI links and original research notes; distribute full text only when its license permits it.

Project-authored code is licensed under [GNU GPL version 3 only](LICENSE). Third-party code, cited papers and product marks retain their own terms. The [figure source register](docs/references/README.md#figure-sources) names the source of each figure. All figures are project artwork. Check contributor permissions and any material authored under an employer or other agreement before making a formal distribution. The repository history alone does not establish those rights.

Internal use does not by itself require public release. If you convey a firmware binary, check GPLv3 Corresponding Source and linked-component obligations for that distribution. Include the applicable build instructions and upstream notices. The table records direct dependencies. Review the actual linked SDK components and their terms before publishing a binary.
