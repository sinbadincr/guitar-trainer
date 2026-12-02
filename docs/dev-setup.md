# Development Setup

How to set up the host and the target device for Guitar Trainer. This document implements the
"Development Environment" section of the constitution (`.specify/memory/constitution.md`) and
must stay consistent with it.

## 1. Topology

```
Windows 11 PC (16 GB RAM, Wi-Fi)
└── VMware Workstation Pro
    └── Ubuntu 24.04 VM (NAT, 6 GB RAM, 4 vCPU)  <- all development happens here
          │
          ├── USB passthrough ───────────────┐
          └── ADB wireless debugging (Wi-Fi) ┴──> Redmi 9T (M2010J19SG, Android 12, MIUI 14)
```

| Task | Connection |
|---|---|
| Daily work: code, install, play-test | Wireless debugging from the VM |
| First-time setup, large installs, native debugging when Wi-Fi is flaky | USB passthrough |
| Acceptance measurements | No cable, no mirroring, no debugger (see section 8) |
| Fallback only | ADB server on Windows (see section 9) |
| Never | `adb tcpip` (unauthenticated legacy ADB over TCP) |

## 2. VMware (Windows side)

The VM keeps its current configuration: NAT networking, 6 GB RAM, 4 vCPU.

1. VM Settings → USB Controller → USB compatibility: **USB 3.1**.
2. The first time the phone is plugged in, VMware asks where to connect it. Choose
   **Connect to a virtual machine** and tick **Remember my choice**. Android re-enumerates the
   USB device when its mode changes (charging, file transfer, debugging authorization);
   remembering the choice keeps it from falling back to Windows.
3. Make sure the VM disk has about 40 GB free for the SDK, NDK, and Gradle caches.

## 3. Router

Give the phone a **fixed IP** (DHCP reservation for the phone's Wi-Fi MAC address). Note: on
Android, per-network MAC randomization is on by default. Either reserve the randomized MAC
shown in the phone's Wi-Fi details, or set "Privacy → Use device MAC" for the home network.

## 4. Phone (MIUI 14)

1. Settings → About phone → tap **MIUI version** 7 times to enable Developer options.
2. Settings → Additional settings → Developer options, enable:
   - **USB debugging**
   - **USB debugging (Security settings)** (requires a signed-in Mi account; MIUI may also
     require a SIM card)
   - **Install via USB**
   - **Wireless debugging**
3. Keep the screen awake while developing (Developer options → Stay awake while charging), and
   later set the app's battery saver to **No restrictions** so MIUI does not kill it.

## 5. Ubuntu toolchain (inside the VM)

### 5.1 System packages

```bash
sudo apt update
sudo apt install -y openjdk-17-jdk unzip git cmake ninja-build clang clangd \
  android-sdk-platform-tools-common
sudo usermod -aG plugdev "$USER"   # log out and back in afterwards
```

`android-sdk-platform-tools-common` installs the udev rules that let a non-root user talk to
the phone over USB. Do **not** use the `adb` package from apt; use the one from the SDK.

### 5.2 Android SDK via cmdline-tools

1. Download "Command line tools only" for Linux from
   <https://developer.android.com/studio#command-line-tools-only>.
2. Unpack it into the expected layout:

   ```bash
   export ANDROID_HOME="$HOME/Android/Sdk"
   mkdir -p "$ANDROID_HOME/cmdline-tools"
   unzip commandlinetools-linux-*_latest.zip -d "$ANDROID_HOME/cmdline-tools"
   mv "$ANDROID_HOME/cmdline-tools/cmdline-tools" "$ANDROID_HOME/cmdline-tools/latest"
   ```

3. Add to `~/.bashrc`:

   ```bash
   export ANDROID_HOME="$HOME/Android/Sdk"
   export PATH="$ANDROID_HOME/cmdline-tools/latest/bin:$ANDROID_HOME/platform-tools:$PATH"
   ```

4. Accept the SDK licenses (read them; this is your decision):

   ```bash
   sdkmanager --licenses
   ```

5. Install the packages. Exact versions are chosen once when the project is scaffolded and
   then pinned in the build files (constitution: pinned toolchain). Until then, list what is
   available:

   ```bash
   sdkmanager --list | grep -E "platforms;|build-tools;|ndk;|cmake;"
   sdkmanager "platform-tools" "platforms;android-<API>" "build-tools;<VER>" \
     "ndk;<NDK_VER>" "cmake;<CMAKE_VER>"
   ```

### 5.3 Memory limits for a 6 GB VM

Add a swap file as a buffer:

```bash
sudo fallocate -l 8G /swapfile
sudo chmod 600 /swapfile
sudo mkswap /swapfile
sudo swapon /swapfile
echo '/swapfile none swap sw 0 0' | sudo tee -a /etc/fstab
```

Limit Gradle in `~/.gradle/gradle.properties` (user-level, not committed):

```properties
org.gradle.jvmargs=-Xmx2g -XX:MaxMetaspaceSize=512m
org.gradle.workers.max=2
kotlin.daemon.jvmargs=-Xmx1g
```

If native builds still run out of memory, lower the parallelism of the native build. This is
configured in the project when it is scaffolded.

## 6. VS Code

No Android Studio. VS Code is the editor; everything else is the CLI.

Extensions:

- **clangd** (LLVM): C++ language server.
- **CodeLLDB**: attach to native code on the device.
- **CMake Tools** (optional): host-side DSP builds and tests.
- A Kotlin language extension (JetBrains' Kotlin LSP). Kotlin support is limited compared to
  Android Studio: no Compose preview, weaker completion for generated `R` classes. This is
  acceptable because the Kotlin UI layer is thin (constitution, Principle III).

If Microsoft's C/C++ extension is installed, disable its IntelliSense
(`"C_Cpp.intelliSenseEngine": "disabled"`) so it does not conflict with clangd.

clangd reads `compile_commands.json`. The Android build (AGP) and the host test build each
produce one; the project's `.clangd` file selects which to use. This is set up when the
project is scaffolded.

## 7. Connecting the phone

### 7.1 USB (first time and fallback)

1. Plug in the phone. In VMware, connect it to the VM.
2. On the phone, set USB mode to **File transfer**, then accept **Allow USB debugging**
   (tick "Always allow from this computer").
3. Verify:

   ```bash
   adb devices -l
   ```

   The phone must show as `device`. `unauthorized` means the prompt was not accepted;
   `no permissions` means the udev rules or the `plugdev` group are missing (section 5.1).

### 7.2 Wireless debugging (daily)

The VM is behind VMware NAT, so QR pairing and automatic port discovery (mDNS) do not work.
Use pairing codes and enter ports by hand.

Pair once per host:

1. Phone: Developer options → Wireless debugging → **Pair device with pairing code**. It
   shows `IP:PAIR_PORT` and a 6-digit code.
2. VM:

   ```bash
   adb pair <PHONE_IP>:<PAIR_PORT>   # then enter the code
   ```

Connect each session:

1. Phone: on the Wireless debugging screen, read the **IP address & Port** line. The port
   changes every time wireless debugging is turned on.
2. VM:

   ```bash
   adb connect <PHONE_IP>:<PORT>
   adb devices -l
   ```

The connection drops when the phone sleeps for a long time, when wireless debugging is
turned off, or when MIUI's battery saver kicks in. Reconnect with the new port.

If both USB and wireless are connected, pick the device with `adb -s <serial>` or by setting
`ANDROID_SERIAL`.

### 7.3 Screen mirroring (optional)

`scrcpy` mirrors the phone screen into the VM over the same ADB connection. It is useful for
play-testing. It costs CPU and GPU on the phone, so **never** run it during measurements.

## 8. Acceptance measurement protocol

From the constitution (Development Environment; Principles II and IV):

1. Use a release or profileable build. No debugger attached.
2. Unplug the USB cable. Close `scrcpy`.
3. Run the measurement on the Redmi 9T. The app writes results to a file on the device.
4. Reconnect (wireless or USB) and pull the results:

   ```bash
   adb pull <device-path> <host-path>
   ```

5. Record the conditions next to the results: build type, battery level, whether the phone
   was warm, and MIUI battery mode.

## 9. Fallback: ADB server on Windows

Use this only if USB passthrough becomes unreliable. Install platform-tools on Windows with
the **same adb version** as the VM. Run the ADB server there with the phone plugged into
Windows, and point the VM's adb client at it. Limitations:

- The server port must be firewalled so that only the VM can reach it, not the whole home
  network.
- `adb forward` opens ports on Windows' localhost, which makes native debugging from the VM
  awkward.

## 10. Troubleshooting

| Symptom | Fix |
|---|---|
| `no permissions` in `adb devices` | Install `android-sdk-platform-tools-common`, join `plugdev`, re-login, replug |
| `unauthorized` | Accept the prompt on the phone; if it never appears, revoke USB debugging authorizations and replug |
| Phone keeps reconnecting to Windows | Re-attach it to the VM and make sure "Remember my choice" is set |
| `INSTALL_FAILED_USER_RESTRICTED` | Enable **Install via USB** in MIUI Developer options |
| `adb connect` fails | Check the current port on the phone; confirm phone and PC are on the same Wi-Fi |
| Build is very slow or killed | Check the swap file and the Gradle memory limits (section 5.3) |
