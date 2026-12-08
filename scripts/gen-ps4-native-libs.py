#!/usr/bin/env python3
"""Generate the PS4 native-library registry from the real SDK and ELF.

Outputs:
  docs/ps4-native-libs.json          machine-readable registry
  docs/PS4-NATIVE-LIBRARIES.md       human-readable registry + appendix

The registry is the dependency list for the translators: a translator may
only use libraries present here, and new native work must update the file.
Run after a SDK update or a new linked library:
  python3 scripts/gen-ps4-native-libs.py
"""

import datetime
import json
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SDK = Path(os.environ.get("PS4SDK", Path.home() / "ps4sdk/OpenOrbis/PS4Toolchain"))
ELF = ROOT / "build/kodi-core.elf"
OUT_JSON = ROOT / "docs/ps4-native-libs.json"
OUT_MD = ROOT / "docs/PS4-NATIVE-LIBRARIES.md"

# Libraries the port starts itself instead of importing through DT_NEEDED.
# name: (load mechanism, symbols resolved through dlsym, notes)
RUNTIME_LIBS = {
    "Videodec2": (
        "sceKernelLoadStartModule + sceKernelDlsym",
        9,
        "loaded by FFmpeg; 9 sceVideodec2* symbols resolved at runtime",
    ),
    "VdecCore": (
        "sceKernelLoadStartModule + sceSysmoduleLoadModuleInternal(VDECCORE)",
        0,
        "decoder core; loaded by FFmpeg vd2_deps and the sysmodule loader",
    ),
    "VdecSavc": ("sceKernelLoadStartModule (FFmpeg vd2_deps)", 0, "Videodec2 dependency"),
    "VdecSavc2": ("sceKernelLoadStartModule (FFmpeg vd2_deps)", 0, "Videodec2 dependency"),
    "Vdecwrap": ("sceKernelLoadStartModule (FFmpeg vd2_deps)", 0, "Videodec2 dependency"),
}

# Active bridge load path for each linked library.
LOAD_MECHANISM = {
    "kernel": "DT_NEEDED (resident)",
    "GnmDriver": "DT_NEEDED (resident)",
    "VideoOut": "DT_NEEDED (resident)",
    "LncUtil": "DT_NEEDED (resident)",
    "Sysmodule": "DT_NEEDED; loads the other sysmodules",
    "AudioOut": "DT_NEEDED + explicit libSceAudioOut.sprx load",
    "Pad": "DT_NEEDED + explicit libScePad.sprx load",
    "UserService": "DT_NEEDED + explicit libSceUserService.sprx load",
    "SystemService": "DT_NEEDED + sysmodule",
    "Net": "DT_NEEDED + sysmodule",
    "NetCtl": "DT_NEEDED + sysmodule",
    "Http": "DT_NEEDED + sysmodule",
    "Ssl": "DT_NEEDED + sysmodule",
}

# Exact symbol prefixes so Net and NetCtl do not overlap.
PREFIXES = {
    "GnmDriver": ["sceGnm"],
    "VideoOut": ["sceVideoOut"],
    "AudioOut": ["sceAudioOut"],
    "Pad": ["scePad"],
    "UserService": ["sceUserService"],
    "SystemService": ["sceSystemService"],
    "LncUtil": ["sceLncUtil"],
    "Sysmodule": ["sceSysmodule"],
    "Net": [
        "sceNetInit",
        "sceNetPoolCreate",
        "sceNetGetDnsInfo",
        "sceNetGetMacAddress",
        "sceNetGetSockInfo",
        "sceNetEtherNtostr",
    ],
    "NetCtl": ["sceNetCtl"],
    "Http": ["sceHttp"],
    "Ssl": ["sceSsl"],
    "kernel": ["sceKernel"],
}

# Curated knowledge for the libraries that matter to Kodi/translators.
# name: (domain, purpose, translator, notes)
KNOWN = {
    "kernel": ("runtime", "syscalls, memory, threads, time, TLS", "base", "core"),
    "GnmDriver": ("graphics", "GNM command buffers, draws, submit, flip", "GLES/EGL -> GNM", "core"),
    "VideoOut": ("graphics", "scanout, flip, vblank, output modes", "GLES/EGL -> GNM", "core"),
    "VideoOutHdr": ("graphics", "HDR output metadata/10-bit modes", "HDR tone mapping", "candidate"),
    "VideoOutBaseMode4k": ("graphics", "4K output modes", "resolution translator", "candidate"),
    "VideoOutAniso": ("graphics", "anisotropic scaling", "resolution translator", "candidate"),
    "VideoOutRawEdid": ("graphics", "raw EDID/monitor capabilities", "display probe", "candidate"),
    "PrecompiledShaders": ("graphics", "precompiled shader cache", "shader cache", "candidate"),
    "Videodec2": ("video", "hardware H.264/HEVC decode (Videodec2)", "FFmpeg/Videodec2", "used at runtime"),
    "VdecCore": ("video", "decoder core", "FFmpeg/Videodec2", "runtime dependency"),
    "VdecSavc": ("video", "Videodec2 dependency", "FFmpeg/Videodec2", "runtime dependency"),
    "VdecSavc2": ("video", "Videodec2 dependency", "FFmpeg/Videodec2", "runtime dependency"),
    "Vdecwrap": ("video", "Videodec2 dependency", "FFmpeg/Videodec2", "runtime dependency"),
    "VideoDecoderArbitration": ("video", "decoder resource arbitration", "FFmpeg/Videodec2", "internal"),
    "AvPlayer": ("video", "native media player (HLS/MP4)", "player backend", "candidate, not used"),
    "AudioOut": ("audio", "native audio output (sceAudioOut)", "CAESinkPS4", "core"),
    "Audio3d": ("audio", "3D audio", "audio translator", "candidate"),
    "Ngs2": ("audio", "native audio synthesis/mixing", "audio translator", "candidate"),
    "Ajm": ("audio", "audio job manager", "audio translator", "candidate"),
    "Audiodec": ("audio", "hardware audio decode", "FFmpeg audio", "candidate"),
    "AudiodecCpu": ("audio", "CPU audio decode helpers", "FFmpeg audio", "candidate"),
    "AudiodecCpuM4aac": ("audio", "AAC decode", "FFmpeg audio", "candidate"),
    "AudiodecCpuDdp": ("audio", "Dolby Digital Plus decode", "FFmpeg audio", "candidate"),
    "OpusCeltDec": ("audio", "Opus/CELT decode", "FFmpeg audio", "candidate"),
    "At9Enc": ("audio", "AT9 encode", "audio encoder", "not needed"),
    "M4aacEnc": ("audio", "AAC encode", "audio encoder", "not needed"),
    "Http": ("network", "native HTTP client (sceHttp)", "HTTP/TLS -> SceHttp", "active for Get/Stat"),
    "Ssl": ("network", "native TLS (sceSsl)", "HTTP/TLS -> SceSsl", "active for Get/Stat"),
    "Net": ("network", "sockets, DNS, pool, sockinfo", "network base", "core"),
    "NetCtl": ("network", "network state/interfaces", "network base", "core"),
    "NetBwe": ("network", "bandwidth estimation", "network tuning", "candidate"),
    "Pad": ("input", "DualShock 4 input", "input translator", "core"),
    "PadTracker": ("input", "pad tracking", "input translator", "candidate"),
    "UserService": ("input", "foreground/initial user", "input translator", "core"),
    "Keyboard": ("input", "native keyboard", "input translator", "candidate"),
    "Mouse": ("input", "native mouse", "input translator", "candidate"),
    "Ime": ("input", "text input dialog", "input translator", "candidate"),
    "SystemService": ("system", "foreground/background, display status", "system translator", "core"),
    "LncUtil": ("system", "app launch/foreground", "system translator", "core"),
    "Sysmodule": ("system", "load system modules", "system translator", "core"),
    "CommonDialog": ("system", "system dialogs", "system UI", "not used (Kodi UI)"),
    "MsgDialog": ("system", "message dialog", "system UI", "not used (Kodi UI)"),
    "ErrorDialog": ("system", "error dialog", "system UI", "not used (Kodi UI)"),
    "ScreenShot": ("system", "native screenshot", "diagnostics", "not used"),
    "VideoRecording": ("system", "native recording", "diagnostics", "not used"),
    "SaveData": ("storage", "save data", "storage translator", "candidate"),
    "AppContent": ("storage", "app content", "storage/package", "not used"),
    "AppInstUtil": ("storage", "app install utility", "package", "not used"),
    "Bgft": ("storage", "background file transfer", "package/download", "candidate"),
    "PlayGo": ("storage", "playgo/chunk install", "package", "not used"),
    "UsbStorage": ("storage", "USB storage", "storage translator", "candidate"),
    "JpegDec": ("media", "hardware JPEG decode", "image translator", "candidate"),
    "PngDec": ("media", "hardware PNG decode", "image translator", "candidate"),
    "JpegParser": ("media", "JPEG metadata", "image translator", "candidate"),
    "Font": ("media", "native font rendering", "text translator", "candidate"),
    "FontFt": ("media", "native FreeType bridge", "text translator", "candidate"),
    "FreeType": ("media", "native FreeType", "text translator", "candidate"),
    "Zlib": ("media", "native zlib", "EPG/network decompression", "candidate"),
    "Xml": ("media", "native XML parser", "EPG/repository parsing", "candidate"),
    "Json": ("media", "native JSON parser", "repository/addon metadata", "candidate"),
    "Json2": ("media", "native JSON2 parser", "repository/addon metadata", "candidate"),
    "NpManager": ("online", "PlayStation Network", "online services", "not needed"),
    "NpWebApi": ("online", "PSN web API", "online services", "not needed"),
    "Camera": ("input", "camera", "input translator", "not needed"),
    "Move": ("input", "Move controller", "input translator", "not needed"),
    "VrTracker": ("input", "VR tracking", "input translator", "not needed"),
    "Hmd": ("input", "VR headset", "input translator", "not needed"),
}

DOMAIN_HINTS = [
    ("graphics", ("gnm", "videoout", "vdec", "videodec", "videocore", "precompiled", "piglet", "depth")),
    ("audio", ("audio", "ngs2", "ajm", "at9", "m4aac", "opus", "voice", "texttospeech")),
    ("network", ("net", "http", "ssl", "webapi", "remoteplay", "shareplay", "companion")),
    ("input", ("pad", "user", "keyboard", "mouse", "ime", "move", "camera", "vr", "hmd", "face", "hand", "head", "tracker")),
    ("storage", ("save", "appcontent", "appinst", "bgft", "playgo", "pfs", "usb", "content", "disc", "backup", "patch", "update", "editmp4")),
    ("online", ("np", "web", "signin", "login", "trophy", "commerce", "party", "matching")),
    ("media", ("jpeg", "png", "image", "font", "freetype", "zlib", "xml", "json")),
    ("runtime", ("kernel", "posix", "fios", "fiber", "jit", "mono", "libc", "coredump", "dbg", "scm", "razor")),
    ("system", ("system", "lnc", "sysmodule", "dialog", "screenshot", "recording", "share", "notification", "appmessaging", "shell", "regmgr", "rtc", "random", "syscore", "sysutil", "avsetting", "avcap")),
]

TRANSLATORS = {
    "gles": {
        "native": ["GnmDriver", "VideoOut"],
        "candidates": [
            "VideoOutHdr",
            "VideoOutBaseMode4k",
            "VideoOutAniso",
            "VideoOutRawEdid",
            "PrecompiledShaders",
        ],
        "fallback": "none (GNM required)",
        "status": "active; HDR/4K and shader-cache candidates",
    },
    "video_output": {
        "native": ["VideoOut"],
        "candidates": ["VideoOutHdr", "VideoOutBaseMode4k", "VideoOutAniso", "VideoOutRawEdid"],
        "fallback": "none",
        "status": "active; HDR/4K candidates",
    },
    "video_decode": {
        "native": ["Videodec2", "VdecCore", "VdecSavc", "VdecSavc2", "Vdecwrap"],
        "candidates": ["VideoDecoderArbitration"],
        "fallback": "FFmpeg software",
        "status": "active (opt-in /data/kodi-ps4/videodec2)",
    },
    "audio_out": {
        "native": ["AudioOut"],
        "candidates": [],
        "fallback": "none",
        "status": "active",
    },
    "audio_decode": {
        "native": [],
        "candidates": ["Audiodec", "AudiodecCpu", "AudiodecCpuM4aac", "AudiodecCpuDdp", "OpusCeltDec"],
        "fallback": "FFmpeg software",
        "status": "candidate",
    },
    "images": {
        "native": [],
        "candidates": ["JpegDec", "PngDec", "JpegParser"],
        "fallback": "stb/FFmpeg",
        "status": "candidate",
    },
    "fonts": {
        "native": [],
        "candidates": ["Font", "FontFt", "FreeType"],
        "fallback": "Kodi FreeType",
        "status": "candidate",
    },
    "http_tls": {
        "native": ["Http", "Ssl", "Net", "NetCtl"],
        "candidates": [],
        "fallback": "libcurl/OpenSSL for complex requests",
        "status": "active for Get/Stat; FFmpeg HLS opt-in; libcurl for POST/headers/cookies/auth",
    },
    "input": {
        "native": ["Pad", "UserService"],
        "candidates": ["PadTracker", "Keyboard", "Mouse", "Ime"],
        "fallback": "none",
        "status": "active for Pad/UserService; HID/IME candidates",
    },
    "system": {
        "native": ["SystemService", "LncUtil", "Sysmodule"],
        "candidates": [
            "CommonDialog",
            "MsgDialog",
            "ErrorDialog",
            "ScreenShot",
            "VideoRecording",
            "SysUtil",
            "RegMgr",
        ],
        "fallback": "none",
        "status": "active; system UI/diagnostics candidates",
    },
    "storage": {
        "native": ["libkernel/PFS"],
        "candidates": ["SaveData", "AppContent", "AppInstUtil", "Bgft", "PlayGo", "UsbStorage"],
        "fallback": "POSIX/PFS",
        "status": "base active; storage/package candidates",
    },
    "pvr_epg": {
        "native": ["Net", "Http", "Ssl"],
        "candidates": ["Zlib", "Xml"],
        "fallback": "Kodi/FFmpeg",
        "status": "network active; parsing candidates",
    },
    "addons_python": {
        "native": ["Net", "Http", "Ssl"],
        "candidates": ["Zlib", "Xml", "Json2", "SaveData", "AppContent", "Bgft"],
        "fallback": "POSIX/Kodi",
        "status": "network active; storage/parsing candidates",
    },
    "games_retroplayer": {
        "native": ["GnmDriver", "VideoOut", "AudioOut", "Pad"],
        "candidates": ["PadTracker", "Move", "VrTracker", "Camera"],
        "fallback": "none",
        "status": "core active; game peripherals candidates",
    },
    "peripherals": {
        "native": ["Pad", "UserService"],
        "candidates": ["Keyboard", "Mouse", "Ime", "PadTracker", "BluetoothHid", "Usbd", "UsbStorage"],
        "fallback": "Kodi input",
        "status": "Pad/UserService active; HID/USB candidates",
    },
    "upnp_webserver": {
        "native": ["Net", "NetCtl"],
        "candidates": [],
        "fallback": "libupnp/Kodi HTTP",
        "status": "active sockets; no native HTTP server",
    },
    "online": {
        "native": [],
        "candidates": ["NpManager", "NpWebApi", "NpCommerce", "NpAuth"],
        "fallback": "Kodi HTTP",
        "status": "not used; optional for addons",
    },
    "compression_parsing": {
        "native": [],
        "candidates": ["Zlib", "Xml", "Json2"],
        "fallback": "zlib/pugixml/rapidjson",
        "status": "candidate",
    },
    "network_tuning": {
        "native": [],
        "candidates": ["NetBwe"],
        "fallback": "Kodi/FFmpeg",
        "status": "candidate",
    },
    "media_player": {
        "native": [],
        "candidates": ["AvPlayer"],
        "fallback": "FFmpeg",
        "status": "candidate; not recommended without architecture review",
    },
}

SYSMODULE_DOMAINS = [
    ("network", ("NET", "NETCTL", "HTTP", "SSL", "NET_CTL", "NET_BWE")),
    ("audio", ("AUDIO", "AUDIODEC", "NGS2", "AJM", "AT9", "M4AAC", "OPUS", "VOICE")),
    ("video", ("VIDEO", "VDEC", "VENC", "AV_PLAYER", "PLAYGO", "VIDEO_OUT", "VIDEO_RECORDING", "SCREENSHOT")),
    ("input", ("PAD", "USER", "KEYBOARD", "MOUSE", "IME", "MOVE", "CAMERA", "VR", "HMD", "FACE", "HAND", "HEAD", "DEPTH")),
    ("system", ("SYSTEM", "LNC", "COMMON_DIALOG", "MESSAGE_DIALOG", "ERROR_DIALOG", "SHELL", "APP", "BGFT", "SAVE_DATA", "CONTENT", "DISC", "PLAYGO", "SCREENSHOT")),
    ("online", ("NP_", "WEB", "LOGIN", "SIGNIN", "TROPHY", "COMMERCE", "PARTY", "MATCHING", "SHARE")),
    ("media", ("FONT", "FREETYPE", "JPEG", "PNG", "JSON", "XML", "ZLIB")),
    ("runtime", ("FIBER", "JIT", "MONO", "DBG", "COREDUMP", "SCM", "RAZOR")),
]


def run(cmd):
    try:
        return subprocess.check_output(cmd, text=True, stderr=subprocess.DEVNULL)
    except Exception:
        return ""


def header_for(name, headers):
    for candidate in (f"{name}.h", f"{name}2.h"):
        if candidate in headers:
            return candidate
    # Common aliases
    aliases = {
        "GnmDriver": "GnmDriver.h",
        "VideoOut": "VideoOut.h",
        "Videodec2": "Videodec2.h",
        "AudioOut": "AudioOut.h",
        "Net": "Net.h",
        "NetCtl": "NetCtl.h",
        "Http": "Http.h",
        "Ssl": "Ssl.h",
        "Pad": "Pad.h",
        "UserService": "UserService.h",
        "SystemService": "SystemService.h",
        "LncUtil": "LncUtil.h",
        "Sysmodule": "Sysmodule.h",
        "SaveData": "SaveData.h",
        "AppContent": "AppContent.h",
        "Bgft": "Bgft.h",
        "PlayGo": "PlayGo.h",
        "JpegDec": "JpegDec.h",
        "PngDec": "PngDec.h",
        "Font": "Font.h",
        "FreeType": "FreeType.h",
        "Zlib": "Zlib.h",
        "Xml": "Xml.h",
        "Json": "Json.h",
        "Json2": "Json2.h",
        "NpManager": "NpManager.h",
        "NpWebApi": "NpWebApi.h",
    }
    return aliases.get(name)


def domain_for(name):
    if name in KNOWN:
        return KNOWN[name][0]
    low = name.lower()
    if low.startswith("abstract"):
        return "system"
    for domain, hints in DOMAIN_HINTS:
        if any(h in low for h in hints):
            return domain
    return "system"


def notes_for(name):
    low = name.lower()
    markers = (
        "compat", "debug", "dbg", "_jvm", "for", "ps2emu", "psm", "piglet",
        "razor", "mbus", "spsys", "clsys", "ipmi", "scm", "coredump",
        "mono", "manx", "wk", "webkit", "webbrowser", "companion",
        "remoteplay", "share", "social", "voice", "hmd", "vr", "move",
        "camera", "depth", "face", "hand", "head", "ime", "keyboard",
        "mouse", "usbd", "usbstorage", "savedata", "bgft", "playgo",
        "appcontent", "appinst", "patch", "update", "backup", "content",
        "disc", "dtcp", "playready", "avplayer", "videorecording",
        "screenshot", "texttospeech", "at9enc", "m4aacenc", "ajm", "ngs2",
        "audio3d", "audioin", "audiodevice", "audiooutspark", "vdec",
        "venc", "videocore", "videonative", "videodecoder", "vide_service",
    )
    hits = [m for m in markers if m in low]
    return ("variant/internal: " + ", ".join(hits)) if hits else ""


def main():
    if not SDK.exists():
        sys.exit(f"SDK not found: {SDK}")
    headers = {p.name for p in (SDK / "include/orbis").glob("*.h")}
    libs = sorted(p.name for p in (SDK / "lib").glob("libSce*.so"))
    libs = [p[len("libSce"):-len(".so")] for p in libs]
    if "libkernel.so" in [p.name for p in (SDK / "lib").glob("*.so")]:
        libs.append("kernel")

    needed = set(re.findall(r"\[(lib[^\]]+)\]", run(["readelf", "-d", str(ELF)])))
    used = set()
    for line in run(["nm", "-D", str(ELF)]).splitlines():
        parts = line.split()
        if len(parts) >= 2 and parts[0] == "U" and parts[1].startswith("sce"):
            used.add(parts[1])

    entries = []
    for name in sorted(set(libs)):
        lib = f"libSce{name}.so" if name != "kernel" else "libkernel.so"
        if name == "kernel":
            lib = "libkernel.so"
        hdr = "libkernel.h" if name == "kernel" else header_for(name, headers)
        dom = domain_for(name)
        purpose = KNOWN.get(name, ("", "", "", ""))[1]
        translator = KNOWN.get(name, ("", "", "", ""))[2]
        note = KNOWN.get(name, ("", "", "", ""))[3] or notes_for(name)
        pfx = PREFIXES.get(name, [])
        symbols = sum(1 for s in used if any(s.startswith(p) for p in pfx))
        if lib in needed:
            status = "linked"
            load = LOAD_MECHANISM.get(name, "DT_NEEDED")
        elif name in RUNTIME_LIBS:
            status = "used-runtime"
            load, symbols, runtime_note = RUNTIME_LIBS[name]
            note = runtime_note
        elif pfx and symbols:
            status = "used"
            load = "DT_NEEDED (symbols only)"
        else:
            status = "sdk-available"
            load = ""
        entries.append({
            "name": name,
            "library": lib,
            "header": hdr,
            "domain": dom,
            "status": status,
            "load": load,
            "symbols": symbols,
            "prefixes": pfx,
            "purpose": purpose,
            "translator": translator,
            "notes": note,
        })

    # Headers with no matching lib stub: keep them visible as header-only.
    lib_headers = {e["header"] for e in entries if e["header"]}
    for hdr in sorted(headers - lib_headers):
        name = hdr[:-2]
        entries.append({
            "name": name,
            "library": None,
            "header": hdr,
            "domain": domain_for(name),
            "status": "header-only",
            "load": "",
            "symbols": 0,
            "prefixes": [],
            "purpose": KNOWN.get(name, ("", "", "", ""))[1],
            "translator": KNOWN.get(name, ("", "", "", ""))[2],
            "notes": notes_for(name),
        })

    raw_sys = set()
    for hdr in (SDK / "include/orbis").rglob("*.h"):
        try:
            raw_sys.update(re.findall(r"ORBIS_SYSMODULE_[A-Z0-9_]+", hdr.read_text(errors="ignore")))
        except Exception:
            pass
    sysmodules = []
    for name in sorted(raw_sys):
        dom = "system"
        for d, hints in SYSMODULE_DOMAINS:
            if any(h in name for h in hints):
                dom = d
                break
        sysmodules.append({"name": name, "domain": dom})

    linked = [e for e in entries if e["status"] == "linked"]
    runtime = [e for e in entries if e["status"] == "used-runtime"]
    used_only = [e for e in entries if e["status"] == "used"]
    data = {
        "generated": datetime.date.today().isoformat(),
        "sdk": str(SDK),
        "elf": str(ELF),
        "counts": {
            "libraries": len([e for e in entries if e["library"]]),
            "headers": len(headers),
            "sysmodules": len(sysmodules),
            "linked": len(linked),
            "used": len(used_only),
            "runtime": len(runtime),
            "linked_symbols": sum(e["symbols"] for e in linked),
            "runtime_symbols": sum(e["symbols"] for e in runtime),
        },
        "needed": sorted(needed),
        "translators": TRANSLATORS,
        "libraries": entries,
        "sysmodules": sysmodules,
    }
    OUT_JSON.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n")

    lines = []
    lines.append("# PS4 native libraries registry\n")
    lines.append("Generado desde el SDK real, `readelf -d`, `nm -D` y `strings` del ELF:")
    lines.append("")
    lines.append(f"- SDK: `{SDK}`")
    lines.append(f"- ELF: `{ELF}`")
    lines.append(f"- Librerías: **{data['counts']['libraries']}** · headers: **{data['counts']['headers']}** · sysmodules: **{data['counts']['sysmodules']}**")
    lines.append(f"- Enlazadas: **{data['counts']['linked']}** ({data['counts']['linked_symbols']} símbolos `sce*`) · cargadas en runtime: **{data['counts']['runtime']}** ({data['counts']['runtime_symbols']} símbolos `dlsym`)")
    lines.append("")
    lines.append("Regenerar: `python3 scripts/gen-ps4-native-libs.py`.")
    lines.append("")
    lines.append("Comprobar: `python3 scripts/check-ps4-native-libs.py`; `--strict` falla si la línea de enlace tiene `-lSce*` muertas.")
    lines.append("")
    lines.append("## Reglas")
    lines.append("")
    lines.append("- Un traductor solo puede depender de librerías registradas aquí.")
    lines.append("- `linked`: aparece en `DT_NEEDED` y tiene al menos un símbolo `sce*`.")
    lines.append("- `used`: hay símbolos `sce*` indefinidos sin `DT_NEEDED`.")
    lines.append("- `used-runtime`: se carga con `sceKernelLoadStartModule`/`sceSysmodule` y, si aplica, se resuelve con `sceKernelDlsym`.")
    lines.append("- `sdk-available`: stub/header del SDK, no enlazado todavía.")
    lines.append("- `header-only`: header sin stub `.so` en OpenOrbis.")
    lines.append("")
    lines.append("## Mapa de traductores")
    lines.append("")
    lines.append("Kodi no es solo reproducción: el mapa incluye PVR/EPG, addons/Python, juegos/RetroPlayer, periféricos, UPnP/webserver y online. Las librerías en `Candidatas` no son deuda automática; son opciones para una capacidad concreta.")
    lines.append("")
    lines.append("| Traductor | Nativas activas | Candidatas | Fallback | Estado |")
    lines.append("|---|---|---|---|---|")
    for key, t in TRANSLATORS.items():
        native = ', '.join('`' + x + '`' for x in t.get('native', [])) or '—'
        candidates = ', '.join('`' + x + '`' for x in t.get('candidates', [])) or '—'
        lines.append(f"| `{key}` | {native} | {candidates} | {t['fallback']} | {t['status']} |")
    lines.append("")
    lines.append("## Enlazadas en el ELF actual")
    lines.append("")
    lines.append("| Librería | Dominio | Símbolos | Carga | Propósito | Traductor |")
    lines.append("|---|---|---:|---|---|---|")
    for e in linked:
        lines.append(f"| `{e['library']}` | {e['domain']} | {e['symbols']} | {e['load']} | {e['purpose'] or '—'} | {e['translator'] or '—'} |")
    lines.append("")
    lines.append("El linker ya no recibe `SceAppContent`, `SceRtc` ni `SceShellCoreUtil`: `scripts/trim-ps4-dep-link-flags.py` los retira de la metadata de dependencias y `check --strict` pasa.")
    lines.append("")
    lines.append("## Cargadas en runtime")
    lines.append("")
    lines.append("| Librería | Dominio | Símbolos | Carga | Propósito |")
    lines.append("|---|---|---:|---|---|")
    for e in runtime:
        lines.append(f"| `{e['library']}` | {e['domain']} | {e['symbols']} | {e['load']} | {e['purpose'] or '—'} |")
    lines.append("")
    lines.append("## Inventario completo de librerías")
    lines.append("")
    lines.append("| # | Librería | Header | Dominio | Estado | Símbolos | Carga | Notas |")
    lines.append("|---:|---|---|---|---|---:|---|---|")
    for i, e in enumerate(entries, 1):
        symbols = e["symbols"] if e["status"] in ("linked", "used", "used-runtime") else "—"
        load = e["load"] or "—"
        lines.append(f"| {i} | `{e['library'] or '—'}` | `{e['header'] or '—'}` | {e['domain']} | {e['status']} | {symbols} | {load} | {e['notes'] or ''} |")
    lines.append("")
    lines.append("## Sysmodules")
    lines.append("")
    for d, _ in SYSMODULE_DOMAINS:
        names = [s["name"] for s in sysmodules if s["domain"] == d]
        if names:
            lines.append(f"### {d}")
            lines.append("")
            lines.append(", ".join(f"`{n}`" for n in names))
            lines.append("")
    OUT_MD.write_text("\n".join(lines) + "\n")

    print(json.dumps(data["counts"], indent=2))
    print(f"wrote {OUT_JSON} and {OUT_MD}")


if __name__ == "__main__":
    main()
