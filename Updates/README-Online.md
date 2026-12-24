# Online Windows setup

The online setup is a self-contained Windows Forms bootstrapper. It downloads the version-matched Inno Setup executable and both data volumes from the public GitHub release. Each file is checked against the SHA-256 and length embedded at build time. The setup retains partial downloads after cancellation or network interruption and retries interrupted transfers. Completed downloads are removed after a successful installation. Users can choose local download and installation folders.

For an offline installation with online-update support, place the online setup beside the matching Windows setup and both `.bin` files, then launch the online setup. It detects and verifies the local files without connecting to GitHub. The original Inno Setup executable can also be run directly with both volumes beside it. Direct installations retain the original offline-only updater until the online setup is run.

After successful setup, the bootstrapper installs the updated CrownUpdates helper into the suite. Its Check online for updates action selects the stable, version-specific online setup from GitHub and verifies the GitHub asset digest before launching it. No credentials are included in the installer.

To build for a new stable release, create the versioned Inno installer and its two data volumes, run `New-OnlineManifest.ps1` with their directory and version, then run `Build-Online.ps1` with that manifest, the output directory and `branding/KKS.ico`. Keep the generated manifest with the source. The build uses the Windows .NET Framework C# compiler. Update the CrownUpdates assembly and channel versions alongside the suite version. The embedded manifest must match the exact public asset bytes.
