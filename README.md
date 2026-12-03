# WinDroid Emulator

Motor de emulação real baseado em **QEMU 8.2.7 LTS** integrado ao Android (C++17 + Android NDK + JNI + Kotlin), projetado para inicializar imagens ISO e discos virtuais (`QCOW2`, `IMG`, `VHD`) e executar instalações reais de sistemas Windows sem exigir acesso root.

---

## 1. Arquitetura do Projeto (8 Módulos)

- **`emulator-core/`**: Motor nativo C++17 (`EmulatorEngine`, `HostDetector`, `QmpClient`), detecção automática de CPU/RAM/`/dev/kvm`, controle via QMP (Pause, Resume, Reset, ACPI Powerdown, Ctrl+Alt+Del) e execução segura via `fork()` + `execvp()`.
- **`qemu-engine/`**: Construtor de argumentos do QEMU (`QemuCommandBuilder`) para `x86_64` e `aarch64`, seleção automática entre KVM e TCG (`thread=multi`), suporte a BIOS (SeaBIOS) e UEFI (OVMF), e wrapper seguro para `qemu-img`.
- **`android-native/`**: Ponte JNI (`libwindroid_jni.so`) conectando o código Kotlin ao `EmulatorEngine` e `QemuImgWrapper`.
- **`virtual-machine/`**: Modelos de configuração (`VmConfig`, `HostCapabilities`) e persistência por máquina virtual (`VmConfigRepository` em JSON privado do app).
- **`storage-manager/`**: Integração com **Storage Access Framework (SAF)** para importar ISOs e gerenciar discos virtuais sem exigir root.
- **`display-engine/`**: Cliente **RFB 3.8 (VNC loopback)** nativo em Kotlin + `VmSurfaceView` com renderização por `SurfaceView` e mapeamento de toque para ponteiro absoluto (`usb-tablet`).
- **`input-manager/`**: Teclado virtual, envio de teclas especiais (Windows Key, Ctrl+Alt+Del) e mapeamento `KeyEvent` -> X11 keysym.
- **`android-app/`**: Aplicativo Android completo (`MainActivity`, `VmDisplayActivity`, `AndroidManifest.xml`, Gradle).

---

## 2. Requisitos de Hardware e Espaço (Realidade Técnica)

| Perfil | Espaço Livre | RAM do Aparelho | Sistemas Recomendados |
| :--- | :--- | :--- | :--- |
| **Testes no Termux + Windows Leve** | **15–19 GB** | **3.6 – 4 GB** | Windows XP, Windows 7 Lite, Tiny10 (1024–1536 MB RAM na VM, disco QCOW2 10–12 GB) |
| **Windows 10 Completo** | **30+ GB** | **6 – 8 GB+** | Windows 10 64-bit (2–4 GB RAM na VM, disco QCOW2 32 GB) |
| **Windows 11 (UEFI + TPM)** | **40+ GB** | **8 – 12 GB+** | Windows 11 64-bit (4 GB+ RAM na VM, disco QCOW2 40–64 GB) |

> **Nota sobre KVM no Android:** Se `/dev/kvm` não estiver presente ou acessível (comum na maioria dos aparelhos sem kernel customizado), o motor seleciona **TCG** automaticamente e limita a recomendação de RAM para evitar encerramento pelo `lmkd` do Android.

---

## 3. Como Testar o Motor Nativo no Termux (Sem Root)

No Termux (`aarch64`), você pode compilar e testar o `emulator-core` + `qemu-engine` usando o QEMU do próprio repositório do Termux (~350 MB de pacotes):

```bash
chmod +x scripts/setup_termux.sh
./scripts/setup_termux.sh
```

Para iniciar uma VM real pela linha de comando do Termux:

```bash
qemu-img create -f qcow2 ~/win_disk.qcow2 12G
./build-termux/windroid_cli_test --iso /sdcard/Download/sua_imagem.iso --disk ~/win_disk.qcow2 --ram 1024
```

Para compilar o **QEMU 8.2.7 LTS** a partir do código-fonte no Termux (otimizado com `-j2` para aparelhos de 3.6–4 GB de RAM):

```bash
chmod +x scripts/build_qemu_termux.sh
./scripts/build_qemu_termux.sh
```

---

## 4. Como Compilar o APK Completo (PC Linux + Android NDK)

1. Defina `ANDROID_NDK_HOME` (NDK r26+) e `ANDROID_HOME` (Android SDK 34).
2. Cross-compile o QEMU 8.2.7 LTS para `arm64-v8a` (empacotado como `libqemu_system_x86_64.so` e `libqemu_img.so` em `jniLibs` para compatibilidade com SELinux do Android 10+):
   ```bash
   chmod +x scripts/build_qemu_ndk.sh scripts/build_apk.sh
   ./scripts/build_qemu_ndk.sh
   ```
3. Gere o APK Debug ou Release:
   ```bash
   ./scripts/build_apk.sh debug
   # ou:
   ./scripts/build_apk.sh release
   ```
