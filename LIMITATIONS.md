# Known limitations

- Windows x64 only. No 32-bit plugin bridge is included. Third-party editor behavior depends on the plugin.
- Audio device behavior depends on the driver and hardware. Physical ASIO playback and listening were not verified during release checks.
- Imported drum kits can have inconsistent rimshot and velocity mappings. String articulations use the available recordings and modeled behavior.
- The legacy Crown-check harness reports eight failures also present in v2.0.38. Its browser-coordinate assumptions no longer match the current tree; dependent history, recall and render checks fail in that scenario. Dedicated instrument, host and workspace checks pass. Legacy external-plugin checks require separately installed plugins.
- Signed offline patch installation requires a publisher key. The updater can open the full stable installer.
- Private amplifier models, commercial drum libraries and third-party plugins are not included. Projects using external media may require relinking.
