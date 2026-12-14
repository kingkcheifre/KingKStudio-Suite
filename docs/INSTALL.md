# Install • Instalar
**Experimental beta / Beta experimental.** Keep independent backups. Conserva copias independientes. Screens and shortcuts inside the apps may remain in English. La selección de idioma se aplica al instalador y las guías.

## English
1. Use the Windows x64 Public Beta EXE from the reviewed release or extract the ZIP. Personal is for the owner's private use. The two installers share one product identity and core payload. No extra captures, paid libraries, plug-ins or drivers are unlocked or copied by Personal.
2. Compare the full result of the PowerShell command below to SHA256SUMS.txt obtained from the verified release. Stop on a mismatch. An unsigned or unfamiliar app may prompt SmartScreen. Check origin, checksum and security alerts before proceeding. If uncertain, cancel. Keep security protections on.
3. Close hosts and standalone apps. Copy Documents\KingKStudio, linked media on other drives, presets, settings and any existing VST3 bundles to a dated backup outside install folders. Check for custom VST3 paths first. Use one copy per identity. Never choose a project folder as the destination.
4. Run Setup, choose English, authorize the machine installation and choose the Suite folder. Complete installs all. Custom allows each standalone and VST3 separately. Select DAW with its two content options for instruments and samples. Choose the optional desktop icons. Find programs under KingKStudio Suite in Start.
5. Standalone programs go under the chosen root. DAW factory content sits beside the DAW in KKS Factory 01 and FluidR3_GM.sf2. USER PACKS normally lives in Documents\KingKStudio\USER PACKS. Plug-ins go to Common Files\VST3 under 64-bit Program Files. The acoustic bank uses ProgramData\KingKStudio\KingKDrums\Factory. These shared destinations are fixed. Keep your imports outside them.
6. Open the new Suite shortcut, rescan and play a project copy. Old standalone apps may coexist. Standard VST3 modules are updated in place. Old uninstallers can remove shared files. Keep rollback packages and reinstall the desired version after removing an older product. No settings migration is run. For external libraries, reconnect drives and relink files.
7. In Windows Settings > Apps > Installed apps remove KingKStudio Suite. Keep backups. Previously existing modules can remain at the updated version. Restore earlier bundles from backup to roll back. Do not remove personal folders.

    Get-FileHash .\KingKStudio-Suite-V1.0.1-Public-Beta.exe -Algorithm SHA256

## Español
1. Usa el EXE público para Windows x64 de la versión revisada o extrae el ZIP. Personal es de uso privado. Ambas ediciones comparten identidad y aplicaciones. Personal no añade capturas, bibliotecas de pago, complementos externos ni controladores.
2. Compara el resultado completo del comando de PowerShell anterior con SHA256SUMS.txt de la publicación verificada. Si difiere, detente. SmartScreen puede advertir sobre programas sin firma o desconocidos. Comprueba procedencia, suma y avisos. Si dudas, cancela. Mantén las protecciones activadas.
3. Cierra anfitriones y aplicaciones. Copia Documentos\KingKStudio, archivos vinculados, ajustes, preajustes y carpetas VST3 a una copia fechada fuera del destino. Comprueba carpetas VST3 personalizadas para evitar duplicados. Evita instalar en una carpeta de proyectos.
4. Ejecuta el instalador, elige Español, autoriza la instalación y selecciona la carpeta. Suite completa incluye todo. Elegir componentes permite instalar aplicaciones independientes o VST3. Selecciona DAW con instrumentos y muestras. Puedes crear accesos en el escritorio. Abre KingKStudio Suite desde Inicio.
5. Las aplicaciones quedan bajo el destino elegido. KKS Factory 01 y FluidR3_GM.sf2 van junto al DAW. USER PACKS suele estar en Documentos\KingKStudio\USER PACKS. VST3 usa Common Files\VST3 en Program Files de 64 bits. El banco acústico usa ProgramData\KingKStudio\KingKDrums\Factory. Estas dos rutas compartidas son fijas. Guarda tus importaciones aparte.
6. Abre el acceso nuevo, analiza complementos y prueba una copia del proyecto. Las aplicaciones anteriores pueden coexistir. Se actualizan los VST3 estándar en su ruta. Los desinstaladores antiguos pueden quitar archivos compartidos. Conserva instaladores anteriores y reinstala la versión deseada después de retirar otra. No se migran ajustes. Reconecta unidades y vuelve a vincular archivos.
7. En Configuración > Aplicaciones > Aplicaciones instaladas quita KingKStudio Suite. Conserva tus copias. Los módulos preexistentes pueden quedar actualizados. Para volver atrás recupera las versiones anteriores. No borres carpetas personales.

## v1.0.1
The Windows installer is unsigned. An Avast CyberCapture conflict was observed during installation. If installation is interrupted, keep antivirus protection enabled, allow analysis to finish and verify the download against SHA256SUMS.txt. If it remains blocked, report the detection to Avast and the project. Do not bypass a security warning.

El instalador no está firmado. Se observó un conflicto con Avast CyberCapture durante la instalación. Mantén la protección activa, espera el análisis y verifica SHA-256. Si continúa el bloqueo, comunica la detección a Avast y al proyecto. No omitas los avisos de seguridad.
