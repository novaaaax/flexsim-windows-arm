# FlexSim 2027 on Windows on Arm

**Experimental community launcher for Autodesk FlexSim 2027 Update 1.** It opens the full desktop editor on a Windows 11 Arm laptop where the stock launcher crashed during startup. The workaround is pinned to one x64 engine build.

| Tested setup | Details |
| --- | --- |
| Computer | HP OmniBook X, NVIDIA RTX Spark N1X |
| OS | Windows 11 on Arm 26H1, build 28000.3782 |
| FlexSim | 27.1.0.185, Education |
| Verified workflow | Start Page, loading a model, 3D viewport, live queue statistics, Run, Stop and exit |

This project is independent of Autodesk. You need your own installed copy, valid license and normal sign-in. The application continues to run under Windows x64 emulation. Save backups before trying it on important models.

## Is this the right workaround?

The original symptom was a crash after the splash screen, before a usable model window appeared. Windows reported an access violation in `USER32.dll`. The same model could run without the desktop interface.

Open PowerShell in the extracted repository folder and run the compatibility check. It reads the installed DLL and verifies its hash and Autodesk signature. You can do this before downloading a compiler.

```powershell
.\Setup.ps1 -CheckOnly
```

If the check fails, **stop here**. A different build needs its own compatibility work. Changing the hash alone is unsafe because the window procedure can move between builds.

## Build and launch

1. Close FlexSim. Allow roughly 2 GB of free disk space for a separate working copy plus space for the compiler.
2. Download the Windows ARM64-hosted **UCRT** toolchain from [LLVM-MinGW releases](https://github.com/mstorsjo/llvm-mingw/releases). Extract the archive. The folder should contain `bin\x86_64-w64-mingw32-clang.exe` and `bin\x86_64-w64-mingw32-windres.exe`.
3. From this repository's folder, replace the toolchain path in the example with your extracted directory. Use a regular PowerShell session. If Windows restricts scripts, review the source and follow your organization's policy.

```powershell
.\Setup.ps1 -Toolchain 'C:\Tools\llvm-mingw'
```

4. Open the file below from **Win + R**. Pin it to Start or make a shortcut if it works for you.

```text
%LOCALAPPDATA%\FlexSimArm\27.1\program\FlexSimArm.exe
```

5. Choose **Open** from the FlexSim Start Page. Start with a copy of a trusted model. Try **Run**, select a queue, check the live counts, then **Stop** and exit.

For a custom installation, add `-InstallDir 'D:\Autodesk\FlexSim 2027 Update 1'` to the check and setup commands. Point to the folder containing `program`. The optional `-BuildOnly` flag outputs a locally compiled executable in a temporary build directory without copying the application. The repository contains source code only.

## How it works

The launcher loads a verified local copy of the original engine and calls its desktop initialization and cleanup functions. During startup it checks the status bar on its own UI thread. For the matching handler, it adds call space when forwarding messages to the original code. It also reserves a 32 MiB main thread stack. Those changes resolved two separate failures in testing. The underlying cause has not been confirmed by Autodesk or Microsoft.

The launcher checks the engine at setup and again before loading it. It does not edit the installed binaries, install a driver, change file associations or modify global emulation settings. The output is an unsigned, locally compiled x64 program. Review the source before running it. See [test results and limitations](TESTING.md).

## Removal and troubleshooting

- **The original shortcut still crashes.** Start `FlexSimArm.exe` directly. Double-clicking a model may use the original launcher.
- **The working copy is out of date.** Updates to the installed product do not update this copy. After a product update, check the new build before using this workaround again.
- **It still fails.** Report your OS build, FlexSim version, CPU/GPU and when the failure happens. Inspect `program\ArmEditor.log` locally. Keep license details, model files and crash dumps private.
- **Remove the workaround.** Close FlexSim. Back up any work you saved under the working copy. Remove only the new `%LOCALAPPDATA%\FlexSimArm\27.1` folder and any shortcut you created. User preferences may be shared with the normal installation.

No Autodesk application, DLL, installer, license, model or credential is included. Autodesk and FlexSim are trademarks of their respective owners.

