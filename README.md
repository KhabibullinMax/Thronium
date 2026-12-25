<div align="center">

<img src="res/public/Throne.png" width="112" alt="Thronium logo">

# Thronium

**Modern, minimalist Qt6 desktop proxy client powered by [sing-box](https://github.com/SagerNet/sing-box) & [Xray-core](https://github.com/XTLS/Xray-core)**

[![Build macOS](https://img.shields.io/github/actions/workflow/status/KhabibullinMax/Thronium/build-macos.yml?branch=dev&style=flat-square&label=macOS%20build)](https://github.com/KhabibullinMax/Thronium/actions/workflows/build-macos.yml)
[![License](https://img.shields.io/github/license/KhabibullinMax/Thronium?style=flat-square&color=6E7781)](LICENSE)

</div>

**Thronium** is a fork of [Throne](https://github.com/throneproj/Throne) focused on a clean, modern, and concise desktop user interface while preserving 100% of the underlying proxy, routing, and testing functionality.

## What's New in Thronium

- **Sidebar Navigation** — Clean left navigation rail (`Profiles`, `Connections`, `Traffic`, `Logs`, `Routing`, `Tools`, `Settings`) replacing bulky legacy dropdown toolbars and permanent bottom splitters.
- **Compact Connection Header** — Quick start/stop control, active profile and routing indicator, and smooth animated pill switches for **TUN** and **System Proxy**.
- **Live Exit IP & Geo-Location** — Automatically displays your active exit IP, flag, and country/city in the top header with click-to-copy and one-click refresh.
- **Modern Themes** — Built-in **ModernDark** and **ModernLight** themes with crisp surfaces, rounded cards, and subtle borders, alongside `System` and classic themes.
- **Unified Traffic & Runtime Stats** — Real-time traffic graph and core runtime metrics combined in a single view.
- **Command Palette (`Ctrl+K`)** — Instant keyboard access to commands, actions, and settings.

## Supported Protocols

- **Modern & Censorship-Resistant**: VLESS, VMess, Trojan, Shadowsocks, Hysteria, Hysteria2, TUIC, AnyTLS, ShadowTLS, NaïveProxy, Mieru, Snell, TrustTunnel, Xray VLESS (XHTTP / XDRIVE)
- **VPN & Tunneling**: WireGuard, AmneziaWG, MASQUE (Cloudflare WARP / RFC 9484 CONNECT-IP), OpenVPN, OpenConnect, IKEv2, SSTP, SSH
- **Standard & DNS**: SOCKS, HTTP(S), DNSTT / VayDNS, MasterDNS
- **Advanced**: Custom Outbound & Custom Config (sing-box & Xray), Outbound Chaining, Extra Core, Auto-Selector

## Installation

### macOS (Apple Silicon & Intel)

Prebuilt macOS `.zip` archives are available in [GitHub Actions (Build macOS)](https://github.com/KhabibullinMax/Thronium/actions/workflows/build-macos.yml) artifacts (and [Releases](https://github.com/KhabibullinMax/Thronium/releases) when published).

1. Unzip the archive and move `Thronium.app` to `/Applications` **before the first launch** (required so privilege escalation for TUN mode succeeds).
2. Because the app is not notarized with an Apple Developer certificate, remove the quarantine flag once:
   ```bash
   xattr -dr com.apple.quarantine /Applications/Thronium.app
   ```

### Building from Source

#### Requirements
- CMake ≥ 3.20, Ninja, C++20 compiler
- Qt 6 (`Widgets`, `Network`, `LinguistTools`, plus `DBus` on Linux)
- Go (for building the sing-box/Xray core)

#### Build GUI (Linux / macOS)
```bash
mkdir -p build
curl -fLso build/srslist.h "https://raw.githubusercontent.com/throneproj/routeprofiles/rule-set/srslist.h"
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build -j
```

## Credits

- Upstream project: [throneproj/Throne](https://github.com/throneproj/Throne)
- Cores & libraries: [SagerNet/sing-box](https://github.com/SagerNet/sing-box), [XTLS/Xray-core](https://github.com/XTLS/Xray-core), [Qv2ray](https://github.com/Qv2ray/Qv2ray), [Qt](https://www.qt.io/), [simple-protobuf](https://github.com/tonda-kriz/simple-protobuf), [fkYAML](https://github.com/fktn-k/fkYAML), [quirc](https://github.com/dlbeer/quirc), [SQLiteCpp](https://github.com/srombauts/sqlitecpp)
- Service logos: [Simple Icons](https://github.com/simple-icons/simple-icons), [theSVG](https://github.com/glincker/thesvg), and [selfh.st/icons](https://github.com/selfhst/icons) (CC BY 4.0)
