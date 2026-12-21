# Release verification

The release executable passed the Workspace, engine, plugin-host, Royal FX, Crown Space FX, Learning Center, Piano Roll tools, project engineering, workflow and native instrument checks. Project Audio checks cover four placements, explicit unique samples and save/reload. Snap checks cover the supported divisions and editing operations.

The legacy Crown-check reports eight failures in both v2.0.38 and v2.0.39. Its synthetic browser clicks assume old fixed row positions and include the hidden legacy Double-Tracked Guitar entry. The resulting history, recall and render checks fail in that test scenario. The older Crown-flow test reports five failures on both builds, with changed browser categories and drag coordinates. The native-check requires external plugins not present in the isolated environment. These failures were retained. Dedicated host and instrument tests pass.

Rendered screenshots were captured from the application using an isolated demo session. Physical audio hardware and every individual interaction were not verified. The installer is unsigned.
