# Changelog

All published packages of the Kodi PS4 port. The Kodi base is always an
official release: currently **22.0-RC2 Piers**
(`d686683a55d50e576dd282f53fb2bf9914931b38`). The package version is
independent of the Kodi version; `d`–`t` are console iterations of the
same RC2 base.

> **Versioning.** Package versions are numbers only (`0.1.3`); the
> source-only GitHub snapshot is tagged separately (`v0.1.3-alpha1`).
> Development builds add a letter suffix (`0.1.2a` … `0.1.2z`, then
> `0.1.2.aa` …). Diagnostic packages such as `0.1.2af`–`0.1.2ah` are
> validation builds, not releases. The official runtime is **`0.1.4a`**; the validated fallback is **`0.1.3ay`**
> (installed; owner quotas, crash-evidence fallback, PVR lock-order fix,
> shutdown logging guard, startup rotation and the TTY shutdown fix; the
> 10-cycle soak **fails** at the 4th enable, PVR-04). **`0.1.3az`** was
> the diagnostic timestamps/SIGSYS cut; it is not a baseline and is no
> longer distributed. **`0.1.4a`** (APP_VER `0.1.4a`) is the
> official runtime-only release line (no static PVR, no FBNeo/FB Alpha;
> `dist/kodi-ps4-0.1.4a.pkg`, 386.662.400 B, SHA-256
> `d48474c70f41563c786e42668866a49eb60b80a7e12f1db910df479a5feab093`,
> 0 errors / 0 warnings, `pkg_validate` PASS); its runtime code is the
> console-validated `0.1.3bd` (boot PASS, clean quit without
> coredump/SIGSYS). The `0.1.4a` binary is validated on console
> 2026-12-03: boot PASS, clean Quit, `crash.log` 0 B, no coredump/SIGSYS;
> `0.1.4b`/`0.1.4c` are diagnostics. `0.1.3at`
> introduced owner quotas and slim
> packaging, `0.1.3au` added the crash-evidence fallback and quota
> validation, and `0.1.3av` was the first PVR-fix cut, superseded by
> `0.1.3aw`. `0.1.3b` is the vanilla release fallback; `0.1.3ay` is the
> validated runtime package. `0.1.3h` and `0.1.3i` are historical
> boot-trace builds.

Legend: ✅ validated on console · 🟡 built/uploaded, pending validation ·
🧪 diagnostic build · ⛔ obsolete/crashy · 🟢 stable fallback ·
🗄️ archived, not installed.

> **Scope (2026-12-03).** El soporte de add-ons de juego es una capacidad
> genérica del host. El runtime es agnóstico al add-on/juego/proveedor:
> no hay paquetes ni lógica por carga concreta. No hay paquetes de juego
> específicos en el alcance activo; las entradas históricas se conservan
> solo como evidencia técnica del lifecycle de add-ons.

## Version order (2026-12-03)

`0.1.4a` (official) → `0.1.4b`/`0.1.4c` (diagnostics) → `0.1.4d`
(planned RT-06). The official `a` was rebuilt clean after `b`/`c`, so its
mtime is newer; the version order is authoritative. `0.1.4-alpha-1` is a
historical pre-release; `0.1.4d1`/`d2` are invalid labels, not releases.

## [0.1.4a] — 2026-12-03 — runtime environment official

**APP_VER:** `0.1.4a`. **Estado:** official runtime-only release;
0 errors / 0 warnings; `pkg_validate` PASS. Runtime code
console-validated as `0.1.3bd`; the `0.1.4a` binary is validated on
console 2026-12-03 (boot PASS, clean Quit, `crash.log` 0 B, no
coredump/SIGSYS).

- PKG: `dist/kodi-ps4-0.1.4a.pkg`, 386.662.400 B, SHA-256
  `d48474c70f41563c786e42668866a49eb60b80a7e12f1db910df479a5feab093`.
- RT-05: generic PRX/SPRX loader (`PS4ModuleHost` + `SoLoader`);
  PRX load/dlsym/call/unload and add-on ABI with 100 instance cycles
  validated in diagnostic builds.
- Diagnostics `0.1.4b` / `0.1.4c` are test probes, not releases.
- Source tag: `v0.1.4a` (official); `v0.1.4-alpha-1` is the previous
  pre-release snapshot.

## [0.1.4-alpha-1] — 2026-12-03 — pre-release (superseded by 0.1.4a)

**APP_VER:** `0.1.4a1` (el nombre largo `0.1.4-alpha-1` no cabe en
`param.sfo`). **Código:** misma base que `0.1.3bd`, con la salida limpia
por `sceSystemServiceLoadExec("exit")`.
**Estado:** runtime-only; 0 errores / 0 warnings; `pkg_validate` PASS.
El código es el `0.1.3bd` validado en consola (arranque y cierre sin
coredump/SIGSYS); el paquete alpha queda pendiente de instalar.

- PKG: `dist/archive/kodi-ps4-0.1.4-alpha-1.pkg`, 386.596.864 B, SHA-256
  `72ae71a71c6a6833e13dc2ca213381cf5ddac7269e82522b105ab8327036dddc`.
- Sin PVR estático, sin FBNeo/FB Alpha; Kodi resuelve sus add-ons.
- Cierre limpio: `PS4RUNTIME stop` + `Exiting`, `crash.log` 0 B.
- GitHub: rama `release/0.1.4-alpha-1`, tag `v0.1.4-alpha-1`, solo
  código; documentación pública en inglés y sin datos de consola.

## [Unreleased] — 2026-12-03 — runtime owners, PVR y evidencia

**Status:** source + host tests PASS; console validation **partial**.
`0.1.3aw` está instalado y corriendo. El ciclo PVR único (disable/enable)
pasa; el soak de 10 ciclos **falla** en el 4.º enable (`PVR-04`) y el
crash de salida quedó documentado. No se declara release.

- Build: la serie FFmpeg se corrigió para aplicar sobre un árbol limpio
  de FFmpeg 9.0.2 (`010` restaurado, `012`/`015` duplicados eliminados,
  copias `016`–`019` completadas, `019` regenerado y conteo de
  `videodec2dec.h` en `017` corregido). `0.1.3bd` es runtime-only.
- Warnings: la compilación completa queda en **0 warnings / 0 errors**.
  Se corrigieron las sobrecargas de `abs` (`fabs`/`labs`/`llabs`), el
  `operator<=>` no soportado por el libc++ de OpenOrbis, una lambda sin
  usar y una indentación engañosa; los avisos de terceros de FFmpeg y el
  `-pthread` de libass se aíslan con flags locales.
- PKG **`0.1.3bd`**: `dist/kodi-ps4-0.1.3bd.pkg`, 386.596.864 B,
  SHA-256 `45cb0d09bf00cf963d08e44c15e69978eb40b26659a7130152d2e351dd4de42c`;
  sin PVR/FBNeo, 0 errores/0 warnings, `pkg_validate` PASS; arranque y
  cierre validados en consola, sin coredump ni SIGSYS.
- Apagado: `0.1.3bc` generaba coredump por `ExceptionCode 12` (SIGSYS)
  al volver de `main`; `0.1.3bd` termina con
  `sceSystemServiceLoadExec("exit")` y evita el `_exit` de libc.

- RT-03: `PS4OwnerRegistry.h` con lifecycle, bytes, pico y cuotas
  soft/hard por add-on; contexto por hilo; `PS4OwnerScope` en
  `CAddonDll`/`CGameClient`/`CPythonInvoker`; `PS4RamHeap` guarda el
  owner en cada bloque y abona el `free` al owner correcto.
- `PS4OWNER` añade `bytes/peak_bytes/soft_mb/hard_mb/denied`;
  `/data/kodi-ps4/owner-limits.conf` permite ajustar sin rebuild.
- Acceso total: la arena usa `direct_total - reserva` (256 MB) en vez de
  un tope fijo de 4 GiB; `PS4_RAM_ARENA_MAX_MB` permite bajarlo.
- Host tests `test-owner-registry.sh` y `test-ram-heap.sh` PASS;
  `runtime-conformance` añade `owner-memory` y `owner-quota`;
  `kodi-ps4` enlazado en `~/kodi-build-ps4`; REA confirma
  `g_ownerIndex`/`g_ownerAdmit`/`g_ownerAccount` y el tope dinámico.
- PKG **`0.1.3at`**: `dist/kodi-ps4-0.1.3at.pkg`, 505.282.560 B,
  SHA-256 `042951c5cb76377f12009adec6d5a1738e2356524d6bc8df839bc98ee96eec5f`;
  `SLIM_PKG=1`, sin payloads de `game.libretro` (Kodi instala los
  add-ons). Subido a `/user/data/pkg` y `/data/pkg`; instalado y
  sustituido por `0.1.3au`/`0.1.3aw`.
- Crash `0.1.3at`: el `crash-regs` del SIGSEGV tenía `stack=unknown` y no
  dejaba `uc-scan`; el handler no tenía el rango de pila del hilo
  principal. `0.1.3au` añade el fallback `sceKernelVirtualQuery(RSP)` en
  `ResolveThreadStack` y corrige `crash-summary.py` para restar la base
  `0x400000` y simbolizar runtime/offset correctamente.
- PKG **`0.1.3au`**: `dist/kodi-ps4-0.1.3au.pkg`, 505.282.560 B,
  SHA-256 `c7d55d3ca0062583e3c9c2ad7067a5c5051960ee62b458133dba806b2f2c6bbe`;
  subido a `/user/data/pkg` y `/data/pkg`; instalado y sustituido por
  `0.1.3aw`.
- Validación `0.1.3au`: cuota forzada de 1 MB para
  `script.ps4.ramprobe` → `owner quota denied owner=2 size=16128
  tag=python-realloc`, add-on completado en 156 ms y Kodi vivo. Crash
  inyectado en worker → `stack=...`, `uc-stack` y `uc-scan` en
  `crash.log`. El hang de PVR de esa sesión fue con el add-on
  **deshabilitado** (no-op), no un teardown; la prueba real se hizo en
  `0.1.3aw`.
- PVR-03: con PVR cargado en `0.1.3aw`, el ciclo único disable/enable
  completa (`PS4OWNER destroy creates=1 destroys=1`, `ADDON: Dll
  Destroyed`; recreate `creates=2 destroys=1`, `PVR Manager: Starting`),
  sin hang ni crash. **El soak de 10 ciclos falla**: tras 3 ciclos, el
  4.º `SetAddonEnabled(true)` queda bloqueado y el worker TTY se ocupa;
  el hilo principal sí procesa el `Quit` y sale a las 12:54:30. Se abre
  **PVR-04**; G-OWNER no se declara.
- Crash de salida `0.1.3aw` (12:54:32): `SIGSEGV` en
  `CLog::FormatAndLogInternal` (`cr2=4`), hilo principal, con
  `stack=0x7eedfc000..0x7eeffc000`, `uc-stack` y `uc-scan`; la pila
  muestra `DllLibCurlGlobal::~DllLibCurlGlobal` → `curl_multi_cleanup` →
  `__funcs_on_exit` → `exit` → `main`. Es un problema de **orden de
  destrucción** al salir, no de PVR/UI. El fallback del main thread queda
  validado. **Reproducido a las 13:12:55** con el mismo `rip/rsp/cr2` y
  otro bloque de 3.957 B (175.543→179.500 B); el `diff` solo cambia
  punteros de heap/ASLR. No hay coredump (`/data/sce_coredumps` vacío);
  hay registros, pila y telemetría (`mem.log`, `ram.log`, `diag.log`), no
  un dump completo. Evidencia:
  `build/logs-aw-pvr04-crash-20261203/CRASH-REPORT.md`,
  `build/logs-aw-restart-crash-20261203/CRASH-REPORT.md`.
- Recomendación `0.1.3av`: `488d91bc…`, 505.282.560 B, primer orden del
  fix PVR-03; **`0.1.3aw`** definitivo:
  `dist/kodi-ps4-0.1.3aw.pkg`, 505.282.560 B, SHA-256
  `c0d096125db20a85017229523125b44f80f475b37e85c88c53cf3ad267231178`;
  subido a `/user/data/pkg` y `/data/pkg`, **instalado y corriendo**.
- **`0.1.3ax`**: `dist/kodi-ps4-0.1.3ax.pkg`, 505.282.560 B, SHA-256
  `c687c313a817655b529e7926af22b03a2e48a92de45190d7b4fb84769ce575d6`;
  slim, subido a `/user/data/pkg` y `/data/pkg`, instalado. Añade
  `PS4RuntimeShuttingDown()` y guards en `debug_callback`, TLS y net
  canary para no loguear después del apagado. La causa real se confirmó
  con `tls-trace` off: `CLog::CanLogComponent` (`0xc7c368`) desde
  `debug_callback` de curl, no TLS.
- **`0.1.3ay`**: `dist/kodi-ps4-0.1.3ay.pkg`, 505.282.560 B, SHA-256
  `b60808e817d553c2562575f70d55985868906839672fed05e0a73be73dd741dc`;
  slim, subido a `/user/data/pkg` y `/data/pkg`, pendiente de instalar.
  Añade rotación de arranque `crash.log` → `crash.log.old` y
  `thread.log` → `thread.log.old`; `scripts/rotate-crash-log.sh` pasa a
  ser offline-only y se niega a rotar en caliente.
  `mem.log`/`ram.log`/`diag.log` ya rotan por sesión/tamaño.
- **`0.1.3az`**: `dist/kodi-ps4-0.1.3az.pkg`, 505.282.560 B, SHA-256
  `b7220152eaf04a32690a41dcb9b2143b81b8100cf78cc54fe02800b52874eeef`;
  slim, subido a `/user/data/pkg` y `/data/pkg`, pendiente de instalar.
  Cada bloque de `crash.log` empieza con
  `=== crash-time YYYY-MM-DDTHH:MM:SSZ t=<epoch> sig=<n>`; se retira
  SIGSYS (12) de los signals instalados para no escribir un bloque falso
  en el `_exit` normal; `service-version` pasa a `v4`.
- **Pivote runtime-only (2026-12-03):** `SLIM_PKG=1` ya no compila
  `game.libretro`/FBNeo/FB Alpha; `PS4_BUILTIN_GAME` queda OFF por
  defecto y `SKIP_PVR_BUILD=1` permite un paquete sin el PVR estático
  legado. `0.1.3bd` se construyó runtime-only (sin PVR/FBNeo) y quedó
  validado en consola: arranque PASS y cierre sin coredump/SIGSYS.
  `0.1.3az` queda como corte diagnóstico de timestamps/SIGSYS, no como
  baseline. Los parches de `pvr.iptvsimple`/`game.libretro` son legado
  diagnóstico y no se amplían; la ruta es el loader/PRX genérico.
- **TTY:** `builtin Quit`/`RestartApp`/`Shutdown` se acknowledgean y se
  ejecutan con timer; `service.py` mueve `run_tty` a un hilo; `tty_ops`
  limpia `busy` obsoleto. Fast path probado (`rc=0`, `busy` vacío); el
  hilo del servicio queda pendiente de reinicio.
- **Warnings de build:** **0 errores / 0 warnings** en `0.1.3bd`.
  Se corrigieron las sobrecargas de `abs` en headers/código Kodi, el
  `operator<=>` no soportado por el libc++ de OpenOrbis, una lambda sin
  usar y una indentación engañosa; los avisos de terceros de FFmpeg y el
  `-pthread` de libass se aíslan con flags locales.
- Evidencia: `docs/sessions/2026-12-03-runtime-owners-memory.md`.

## Deprecaciones y retiradas — 2026-12-03

- **Archivo histórico de add-ons de juego:** retirado del índice y de
  `docs/`. Los add-ons de juego son una capacidad genérica del host; no
  hay paquetes ni datos de juego en el PKG.
- **Etiqueta de diagnóstico de add-on de juego:** retirada. El release
  debe quedar sin trazas por add-on; las trazas de juego no entran en la
  build de release.
- **Tope fijo de 4 GiB de la arena:** sustituido por
  `direct_total - reserva` (256 MB) con `PS4_RAM_ARENA_MAX_MB` como
  límite inferior opcional. El valor de 4 GiB queda solo como evidencia
  de la sonda y fallback si el kernel no informa del total.
- **`thread_local` en el camino de `malloc`:** descartado desde
  `0.1.3q`/`0.1.3r`; se usa `atomic` + `__builtin_thread_pointer()`.
- **Payloads estáticos de `game.libretro` en el PKG slim:** retirados;
  Kodi instala sus add-ons. El enlazado estático del cliente de juego
  sigue como deuda técnica hasta RT-05 (loader PRX).
- **`port/diag`:** serie de desarrollo, no se publica ni se usa para el
  PKG de release. `0.1.3av` fue un corte intermedio; `0.1.3aw` es el
  actual.
- **Documentación con estado supuesto:** cualquier afirmación de
  “validado” exige log de consola; las hipótesis se marcan como
  propuestas (p. ej. PVR-03 antes de probar con el add-on cargado).

## [0.1.3r–0.1.3af] — 2026-12-02 — 🧪 Runtime, vídeo y add-ons

**Status:** diagnostic builds, **not releases**. The release/fallback
remains `0.1.3b` (vanilla Kodi 22.0 RC2). The console ran `0.1.3y` for
most of the day; `0.1.3z`–`ae` are the instrumentation/runtime series.
`0.1.3ac` installed correctly (package hash `cd094006…`, verified against
`/user/app/FGNM00012/app.pkg`) but crashed during `InitStageOne`, before
Kodi opened its log. `0.1.3ad` moves the runtime start after logging and
adds an early boot trace; `0.1.3ad` boots on console. `0.1.3ae` fixes the
reclaim cooldown, which was 1000× too short because `CurrentHostCounter()`
returns nanoseconds.

**Packages (FGNM00012):**
- `0.1.3r` — TLS/thread hint fix (`71a99fa4…`); startup no longer
  aborts reading an unreserved TLS slot.
- `0.1.3s` — PVR green: 370 channels in 505 ms, `domain=1` direct,
  0 `bad block` (`5f6bc234…`).
- `0.1.3u` — 8 KB per-file threshold, game core pinned to domain 3,
  reserve back to 64 MB (`8d98f7d3…`).
- `0.1.3v` — flex policy (`flex_floor`/`flex_critical`/threshold),
  `mem-policy.conf` (`fd44852d…`).
- `0.1.3w` — `needed = max(needed, kMinBlock)`; root cause of every
  `free ignored: bad block` (`6dbb67af…`).
- `0.1.3x` — game `Create()` trace (not compiled; superseded).
- `0.1.3y` — trace compile fix, `ALLOW_MISSING_GAME=0` (`a03cd42c…`).
- `0.1.3z` — `PS4GAME` instrumentation in `CAddonDll::Create`/
  `CreateInstance` and `CGameClient::Initialize`, plus
  `game-create-ok` marker (`d36da822…`); **not installed**.
- `0.1.3aa` — runtime F1.1: `PS4RUNTIME`/`PS4GAME` events and memory
  snapshots (`10d4179e…`).
- `0.1.3ab` — fix CE-34878 in the video decoder error path: null/freed
  `m_pCodecContext` guards in `GetPicture`/`GetPictureCommon`/`Reset`
  and `m_pVideoCodec` in `ProcessDecoderOutput` (`c676280f…`).
- `0.1.3ac` — runtime F1.2 partial: `PS4RuntimeReclaim` under 32 MB
  (`guard-critical`), inactive windows/PVR logo cache, `ps4_ram_trim`
  (`cd094006…`). Installed; crashed at launch before `kodi.log`
  (package hash matched, so the image was correct).
- `0.1.3ad` — runtime start moved out of `CPlatformPs4::InitStageOne()`
  to `CApplication::Create()` after `GetLogging().Initialize()`;
  `boot-trace.log` markers with `write(2)`; reclaim guards for missing
  GUI/PVR; closes the pre-log crash window. `b51b4725…`,
  894.959.616 B; booted on console (boot trace complete). TVGuide with
  370 channels reached `flex=0` and aborted at 15:33:17 (SIGABRT; Kodi
  restarted at 15:33:37); el add-on no estaba en ejecución.
- `0.1.3ae` — fix the reclaim cooldown: `CurrentHostCounter()` returns
  nanoseconds, so `nowMs` was microseconds and every 10 s guard fired
  every ~1 s. Use `CurrentHostFrequency() / 1000`; normal guard 2 s,
  GNM 1 s, critical reclaim 10 s. `f701a7f5…`, 894.959.616 B; uploaded
  and validated on console: 4 reclaims in the first 44 s, ~5/min;
  `flex=11 MB` stable; 0 `bad block`/`free ignored` in the `ae`
  session; no new crash.
- `0.1.3af` — `game.libretro` compatibility for Kodi 22: add
  `CGameLibRetro::CreateInstance` so the game client instance is
  returned (`hdl=this`, `ADDON_STATUS_OK`) instead of the
  `CAddonBase` default `ADDON_STATUS_NOT_IMPLEMENTED`. Fixes the
  “internal error” when opening FB Alpha/FBNeo games. `99541c5b…`,
  894.959.616 B; uploaded to `/data/pkg`, pending console validation.
- `0.1.3ag` — prefix the FB Alpha core's internal globals with
  `FBALPHA_` (keeping `retro_*` public for the binding) so its
  `retro_load_game()` cannot bind to FBNeo's `BurnDrv`/`MSM5205` in the
  static link; log the real core name in `game-create.log`.
  `1fd54907…`, 895.090.688 B; uploaded, but the crash persisted; the
  `FBALPHA_` prefix is retained as static-link hardening and is superseded
  by `0.1.3ah`.
- `0.1.3ah` — fix the real add-on de juego crash: `CGameLibRetro::CreateInstance`
  returned `this` (`CAddonBase` base) instead of the `CInstanceGame`
  subobject (`this+0x18`); Kodi called the wrong vtable and the SIGSEGV
  landed in `MSM5205Reset`. Patch `0004` now uses
  `static_cast<kodi::addon::CInstanceGame*>(this)`; the `FBALPHA_` prefix
  stays as static-link hardening. `5f381d1a…`, 895.090.688 B; **validated
  on console**: `create-instance status=0`, `CGameClient::Initialize ok`,
  `Loading game-package.zip`, 59.180 fps/31602 Hz, `RetroPlayer[RENDER] 304x224`,
  `playing=true`, no new `crash.log`; screenshot `screenshot00060.png`.
- `0.1.3ai` — fix the exit crash: `CInstanceGame` leaves
  `globalSingleInstance` pointing at the destroyed add-on, and the next
  instance construction throws `std::logic_error`. `0006` clears it in
  `~CGameLibRetro`; `destroy:` traces are deferred because `PS4_STEP` is
  declared below the destructor. `6ee1a48c…`, 895.090.688 B; uploaded and installed as `ai`; add-on de juego
  load validated, exit-to-menu validation pending.
- `0.1.3aj` — game runtime: the flexible pool was exhausted by 2 MiB
  thread stacks (42 concurrent in `thread.log`), so the FBNeo game loop
  could not even be created (`thread constructor failed`). Native and
  Python stack floors are now 512 KiB; the AE sink cache drops from 250 ms
  to 50 ms and no longer sleeps in `AddPackets`; `PS4AudioSink` submits
  whole chunks directly; the memory guard normal threshold drops from
  96 MB to 48 MB; FB Alpha is built `-O3 -fomit-frame-pointer` and both
  cores use `-march=btver2 -mtune=btver2`. `7248eb40…`, 895.549.440 B;
  **built/uploaded, pending console install and add-on measurement**.
- `0.1.3al` — runtime F0/F1. F0: `SFO_VERSION` is derived from `VERSION`
  (the `-alpha1` suffix no longer breaks the 8-char limit); HDR is not
  advertised by default (`HDR_READY=1` only when the 10-bit/PQ pipeline
  exists); `prod` keeps the game add-ons (no slim); `collect-diag` gathers
  `glshim-shim.log`/`thread.log`/`perf.log`/`boot-trace.log`;
  `acceptance-metrics.py` gates FPS/GPU/pacing/flex/threads/crashes;
  `CMakeLists` uses `${DEPS_PS4}`. F1: static add-on registry
  (`FindBuiltinAddon`) instead of hardcoded IDs; `CAddonDll` clears
  `globalSingleInstance` before destroying, contains exceptions,
  destroys a failed base, does not record failed instances and guards
  `destroy_instance`; `m_ifc{}`; `SoLoader` handles a null `dlerror()`;
  `CAddonStatusHandler` checks the callback. `game.libretro`
  `0003`/`0005`/`0006`/`0007` removed; `0001`/`0002`/`0004` remain
  (`0004` regenerated to apply without `0003`). `PS4GAME` and
  `game-create-ok` removed from the release. `45b5218e…`, 895.549.440 B;
  **built/uploaded, pending console install and add-on/PVR/exit validation**.
- `0.1.3am` — runtime F2.1. Direct memory is the generic default (the
  flexible pool was still exhausted because the heap facade was opt-in
  by marker): `PS4_RAM_HEAP=0` or `/data/kodi-ps4/ram-heap-off` opts out;
  `PS4BulkAlloc` uses AUTO by default (`PS4_BULK_AUTO=0` or
  `bulk-auto-off` opts out); `AlignedMalloc` routes textures/logos
  through `ps4_heap_alloc_aligned` instead of `posix_memalign`; the
  heap threshold and flex policy are cached so the hot allocation path
  does not re-read the environment or policy file. This keeps `flex`
  available for pthread stacks and mspaces and removes the
  `CThread::Create`/`std::system_error` abort seen on salida del add-on.
  `8a6e7b2f…`, 895.549.440 B; **built/uploaded, pending console install
  and add-on/PVR/exit validation**.
- `0.1.3an` — runtime F2.2. `am` showed that direct memory alone did not
  free flex: the first `ca-mode` marker dropped flex by 74 MB while
  building the OpenSSL `X509_STORE`/`SSL_CTX` (118 CA certs), and 22 live
  threads held 44 MB of 2 MiB stacks. `PS4CryptoSetDirectAllocator()`
  installs `CRYPTO_set_mem_functions` over `ps4_ram_alloc/realloc/free`
  at runtime start, before libcurl initializes; `__wrap_pthread_create`
  caps stacks at 1 MiB. Expected flex after boot ~100 MB, `ca-mode`
  without the 74 MB drop, and salida del add-on without the
  `CThread::Create` abort. `cf2c6c7f…`, 895.549.440 B;
  **built/uploaded, pending console install and add-on/PVR/exit
  validation.**
- `0.1.3ap` — runtime host lifecycle (generic): a single-object add-on
  (`CAddonBase` + `CInstanceGame`) could be deleted twice on teardown.
  `CInstanceGame::~CInstanceGame()` now
  clears `globalSingleInstance`; `ADDONBASE_DestroyInstance` skips the
  delete when `globalSingleInstance == instance->hdl`; `CAddonDll::
  Destroy` clears the pointer after `destroy`. This applies to any
  single-instance add-on. Also carries the `free-trace`/main-stack scan
  diagnostics (off unless `/data/kodi-ps4/free-trace` exists).
  `dbc0187a…`, 895.549.440 B; **boot/clean-quit conformance PASS**
  (`build/logs-ap-{boot,quit}-20261203`); single-object
  create/destroy cycle pending.
- `0.1.3ar` — build/runtime environment fix found with REA: `package-port.sh`
  applied the port to `src/kodi` but the add-ons compiled against stale
  devkit headers in the build tree. `client.cpp.obj` still had the old
  `ADDONBASE_DestroyInstance` condition and the default
  `CInstanceGame` destructor, so `ap` did not actually contain the
  single-object lifecycle fix. The package script now syncs
  `src/kodi/xbmc/addons/kodi-dev-kit/include/kodi` into
  `$BUILD_DIR/build/include/kodi` after apply/verify, before building
  `pvr.iptvsimple` and the packaged add-ons. `3add14b3…`, 895.549.440 B; REA on
  the new `client.cpp.obj` (`850346db…`) confirms the new
  `globalSingleInstance == instance->hdl` condition and the destructor
  that clears the pointer. PVR cycle validated on console:
  `destroy active=0 creates=1 destroys=1`, recreate `creates=2
  destroys=1`, `ADDON: Dll Destroyed` once, no new `crash.log` block.
- `0.1.3as` — video teardown guard. REA on `misc.o` showed
  `clearcolortarget_impl` calling `__assert_fail("colorbuf")` when the GNM
  command buffer cannot allocate the clear constants. This abort was
  reached from `PackVideoToRGBA`/`glClear` while playing/closing IPTV/fullscreen.
  Both `clearcolortarget_impl` and `cleardepthtarget_impl` now skip the
  clear if `colorbuf`/`descset` is null instead of aborting. The underlying
  command-buffer pressure/teardown ordering remains F3/RT-10.
  `d5adffe6…`, 895.549.440 B; `misc.o` rebuilt without the
  `clearcolortarget_impl` assert; **uploaded, pending IPTV/close
  validation**.

### Added

- `PS4GAME` trace for the full game-addon init path; `game-create.log`
  shows the FBNeo core load and `need-settings`.
- `PS4RUNTIME` telemetry: add-on/game events, `pressure-low/ok`,
  `reclaim-begin/end`, snapshots per domain in `ram.log`.
- Runtime F1.2 partial reclaim (`PS4RuntimeReclaim`, opt-out marker
  `/data/kodi-ps4/runtime-reclaim-off`).
- Logos M3U restored; EPG logos remain off until the LRU/compressed
  cache is implemented (F1.2 pending).
- Design docs: runtime vs microkernel, task manager, add-on map,
  pointer/ownership contracts.

### Fixed

- `0.1.3ac` launch crash: `PS4RuntimeStart()`/`PS4MemCanaryStart()` ran
  in platform `InitStageOne`, before Kodi's logger. Any failure there
  produced a black screen, a system CE-34878 and no `kodi.log`/
  `diag.log`. `0.1.3ad` starts the runtime after the logger and writes
  `/data/kodi-ps4/boot-trace.log` at each step.
- Reclaim now checks `CServiceBroker::GetGUI()` and the PVR manager is
  started before touching windows/logo caches.
- `0.1.3ae`: the memory/GNM/critical guards now convert
  `CurrentHostCounter()` (ns) to milliseconds with
  `CurrentHostFrequency() / 1000`. `0.1.3ad` logged 12 reclaims in 20 s
  with `flex=1..27 MB`; the intended cooldown is 10 s.

### Known issues

- TVGuide with 370 channels: `flex` reaches 0 KB and the process aborts
  (SIGABRT, 15:33:17 in `0.1.3ad`); Kodi restarts at 15:33:37. The
  last SIGABRT has no app frames; the FBNeo frames in `crash.log` are
  from an earlier add-on session (14:13). `0.1.3ae` fixes the 1 s reclaim
  churn (validated: ~5/min, `flex=11 MB`), but the visible logo textures
  still exhaust flex: the LRU/compressed cache (F1.2) and separating
  the critical reclaim from the aggressive texture cleanup are the next
  required fixes. Evidence: `build/logs-crash-20261202-tvguide/` and
  `build/logs-ae-20261202/`.
- add-on de juego/FB Alpha: `0.1.3af` fixed the instance (`create-instance`
  proceeds), but the FB Alpha item then crashed in FBNeo's
  `MSM5205Init` (SIGSEGV `rip_off=0x12de045`) while `CORE: fbalpha` was
  selected. Both cores are statically linked; `0.1.3ag` prefixes the
  FB Alpha internal globals with `FBALPHA_` and logs the real core name
  in `game-create.log`. Pending console validation.
- `h264_videodec2`: `CreateDecoder 0x811d0100`; software decode works
  with `flex=19 MB` and 4 threads.
- `flex=0` decoder path must be validated with the `0.1.3ab` fix; no
  new SIGSEGV expected.
- Logo cache/LRU, per-addon budgets, task manager/scheduler and
  install/uninstall cycles remain open (F1.2/F2).

## [0.1.3j–0.1.3q] — 2026-12-01 — 🧪 direct-RAM diagnostic series

**Status:** diagnostic builds, not releases. `0.1.3q` is building; it
routes the PVR/EPG to the direct arena. The release/fallback remains
`0.1.3b` (vanilla Kodi 22.0 RC2); `port/` is untouched.

**Packages (FGNM00012):**
- `0.1.3j` — 4 GiB direct arena + Python RAW hook (`a19eeb91…`).
- `0.1.3k` — heap init/cache fix (`aeb86a3e…`).
- `0.1.3l` — per-domain `ram-stats` (`3006156f…`).
- `0.1.3m` — `kodi::Log` fallback for built-in cores (`d14f21ed…`).
- `0.1.3n` — C `malloc` wrap to direct (`e30643f7…`, 894.959.616 bytes).
- `0.1.3o` — PVR memory-budget guard fix (`80c9959f…`, 894.959.616
  bytes).
- `0.1.3p` — budget ceiling raised (superseded by `0.1.3q`; build
  cancelled).
- `0.1.3q` — PVR/EPG pinned to the direct arena (`ps4_ram_set_thread_domain`
  + `Ps4DirectDomainScope`), `1492c243…`, 894.959.616 bytes. **Broken:**
  the `thread_local` hint read an unreserved TLS slot (`%fs:0 - 0xe0`) and
  sent every allocation to the arena; startup aborted. Superseded.
- `0.1.3y` — fixed `0003-ps4-create-trace` (the step was between `}` and
  `catch` and did not compile; `ALLOW_MISSING_GAME=1` hid it). Builds now
  fail loudly, `a03cd42c…`, 894.959.616 bytes.
- `0.1.3x` — `0003-ps4-create-trace` (not compiled: see 0.1.3y),
  `7e20fc77…`.
- `0.1.3w` — `needed = max(needed, kMinBlock)` in the arena allocator
  (root cause of every `free ignored: bad block`), `6dbb67af…`,
  894.959.616 bytes.
- `0.1.3v` — flex policy (`ps4_ram_choose_domain`: hint → critical →
  floor → threshold → flex), `mem-policy.conf`, threshold read after
  `/data` mounts, `fd44852d…`, 894.959.616 bytes.
- `0.1.3u` — threshold from `/data/kodi-ps4/heap-threshold-kb` (8 KB),
  game core pinned to domain 3 (`0002-ps4-direct-arena`), reserve back to
  64 MB, `8d98f7d3…`, 894.959.616 bytes.
- `0.1.3r` — thread hint reimplemented with atomics keyed on
  `__builtin_thread_pointer()` (reads `%fs:0` only, no TLS block),
  `71a99fa4…`, 894.959.616 bytes.

### Added

- `PS4RamHeap` arena raised to **4 GiB**, reserve **256 MB**, 64 MB
  `WB_ONION` segments, 2 MB alignment, 256 KB flex/direct threshold;
  domains P0–P5 for core/UI, PVR, Python/add-ons, video, textures and
  add-on install.
- Python `PyMem_SetAllocator(PYMEM_DOMAIN_RAW)` → direct (pymalloc 1 MB
  arenas); `operator new/delete` → `ps4_heap_*`.
- `--wrap=malloc/free/realloc/calloc`: C allocations ≥256 KB (game
  cores, FFmpeg, curl, PVR) go direct; small ones stay in flex.
- `ps4_ram_set_thread_domain()`: a thread can pin **every** allocation to
  one direct-memory domain regardless of size. `pvr.iptvsimple` sets
  P1 (PVR/EPG) while `LoadPlayList()`/`LoadEPG()` run, so the M3U, XMLTV,
  channels and EPG never compete for the small flexible pool.
- `ram-stats` marker: per-domain usage every 5 s in `ram.log`.
- `kodi::Log` fallback for built-in add-ons/cores with a null or invalid
  `CPrivateBase::m_interface` (add-on de juego crash).
- File bridge `/data/kodi-ps4/bridge-cmd.txt` via
  `service.ps4.heartbeat` for remote `ActivateWindow`/`RunAddon`/`play`
  during diagnostics.

### Fixed

- `ps4_heap_enabled()` no longer caches a false result before `/data` is
  mounted; `PS4RamHeapInit` publishes `PS4_RAM_HEAP=1`; the runtime calls
  the heap before bulk/probe.
- The direct heap is visible in `ram-stats` (P2 peak) instead of only
  being inferred from `mem.log`.
- `PS4MemoryLoadBudget` no longer starves the PVR: reads ≤64 KB are always
  allowed, the guard drops from 64 MB to 16 MB, and `PS4MemoryLoadLimit`
  returns at least 1 MB so LZMA/EPG buffers can be sized. With `flex=14 MB`
  the old guard denied even 1 KB and `pvr.iptvsimple` could not read the
  M3U (`no memory budget at 1023 bytes`).

### Known issues (not fixed)

- 1080p local/IPTV playback: `Videodec2 requested but not built` →
  software decode + `flex=0`; decoder frames are not in the direct heap.
  Needs Videodec2 or direct video buffers.
- `zip://` VFS: `zip://%2f.../default.py not found` / `Errno 22`; ZIP
  installation from the UI is blocked. A manual add-on folder works.
- add-on de juego: `0.1.3m` still crashed in `kodi::Log` with a corrupted
  `m_interface` after `flex=0`; the C `malloc` wrap in `0.1.3n` is the
  fix under test.
- `CZipManager` maps have no mutex (suspected race in an earlier crash).
- The crash handler writes 81–95 nested blocks and Crash Reporter deletes
  the coredump; hardening pending.
- The `0.1.3i` package on the console is `BREW99998` (test title) and
  aborts in `CLog::Initialize` (spdlog log path); it is not Kodi
  `FGNM00012`.

**Evidence:** `docs/sessions/2026-12-01-ram-heap.md`,
`docs/sessions/2026-12-01-crash-addontest.md`,
`docs/PS4-KODI-PLATFORM-MAP.md`, `docs/PS4-RAM-HEAP.md` §9/§11.

## [0.1.3i] — 2026-11-30 — 🔎 early-boot diagnostic

**Status:** diagnostic build, validated and uploaded; not a release.
**Package:** `kodi-ps4-0.1.3i.pkg` (854 MB, SHA-256
`c7bf56a3aad876415ddee18b153e04c413b3626da7b81ae3380cc86be56bb5bb`).
**Fallback:** `kodi-ps4-0.1.3b.pkg`.  `0.1.3h` is broken at early boot
and was removed from the console.
**Slim repackage:** `kodi-ps4-0.1.3i-slim.pkg` (482 MB, SHA-256
`67776aa6007ca8cda98e429a6f38ef36ea22a3670ba65e2c7a388780da64067a`)
removes the 159 MB FBNeo `.a` placeholder, game payloads, Python tests
and webinterface/GL payloads.  Built and validated; the upload failed and
the console went offline, so the old 854 MB package may still be there.

### Added

- `PS4BootLog()` writes `/data/kodi-ps4/boot.log` only when
  `/data/kodi-ps4/boot-trace` exists.  Markers cover
  `CApplication::Initialize`/`Create`, `CPlatformPs4::InitStageOne`,
  `PS4RuntimeStart` (perf/safety/bulk/log), and
  `CWinSystemPs4GLES` display/surface/window init.
- `/data/kodi-ps4/runtime-off` makes `PS4RuntimeStart()` return without
  touching the runtime; this isolates the new runtime from the shim/core.
- `0.1.3b` bridge baseline confirmed: build `20261130-bc535b54d5-dirty`,
  no `PS4RUNTIME`, `flex=10.240 KB`, `direct=4.587.456 KB`,
  `rssmax=609.168 KB`; `ActivateWindow(Home)` and `TakeScreenshot`
  commands are consumed by `service.ps4.heartbeat` (screenshot fails in
  `glReadPixels`, not in the bridge).

### Evidence

- After a full reboot, `0.1.3h` still dies before `kodi.log`: coredump
  `BREW99998_1796088454`, shim session `t=1796088453`, no
  `Starting Kodi`, no canaries (`crash.log`/`mem.log` static).
- The 22:22 session (`t=1796088148`) left no coredump, consistent with a
  hang before Kodi logging.
- `0.1.3b` runs and is controllable via
  `/user/data/kodi-ps4/bridge-cmd.txt`; this is the working baseline.

### Pending

- Install `0.1.3i`, launch with `boot-trace`, collect `boot.log`; if the
  last marker is `runtime-*`, create `runtime-off` and relaunch to
  confirm.  Remove the diagnostic markers before a release.

## [0.1.3h] — 2026-11-30 — 🧭 alignment, canaries and EPG cap

**Status:** built, packaged, validated and uploaded; console validation pending.
**Package:** `kodi-ps4-0.1.3h.pkg` (854 MB, SHA-256
`a74a48c78438786500326d723634f3587819c0b8d64cfadb41bdbdfdbc6c8f39`).
**Fallback:** `kodi-ps4-0.1.3b.pkg`. `0.1.3g` is superseded.

### Added

- `PS4BulkMemory`: compile-time header alignment asserts, validated header
  canary, expected/actual magic+canary and a `bulk-header` stack on a bad
  header, explicit 64-byte data / 64 KiB base alignment checks, and a
  self-test that logs `align=0x...`, `align_ok`, `canary_ok` and
  `header_canary_ok`.
- `PS4_BULK_GPU_READ` now forces DIRECT and never falls back to FLEX
  (FLEX is not GPU-visible); FLEX+GPU-read is rejected with a stack.
- `ThreadStackGuardCheck()` appends a `thread-canary` stack on corruption;
  `crash.log` adds `rip`/`rip_off` to the image/stack dump.
- `pvr.iptvsimple` `0006-epg-string-caps.patch`: bounds `title`, `desc`,
  `sub-title`, `category` and credits to 256 KiB and reserves 4 KiB in
  the join.  Normal EPG text is unchanged; a malformed/hostile XMLTV can
  no longer grow a 6 MB `std::string` and exhaust flex.

### Evidence

- The 0.1.3b crash is symbolized in
  `build/logs-crash-20261130-2053/SYMBOLS.md`: the first `alloc-fail` is
  a 6 MB EPG string with `flex=3072KB`, followed by an exception-cleanup
  fault with `rbp=2`.  It is not FBNeo; the direct `addr2line` mapping
  omitted the `0x400000` load base.
- Alignment contract: the shim's 2-byte unit is texel/pitch (NV12/RG8),
  not pointer alignment.  CPU/SSE buffers are 16-byte aligned
  (`MEM_MIN_ALIGN=16`, `arena_alloc` 16), large sections 64 KiB, GNM
  resources 256 B/4 KiB.  `PS4BulkMemory` returns 64-byte data (128 with
  the current header); DIRECT bases are 2 MiB/64 KiB aligned.
- `kodi-port capture/check` OK (13 patches, 19 overlays); Kodi core and
  `pvr.iptvsimple` rebuilt; `pkg_validate` OK; ELF/.nm archived in
  `build/symbols/`.
- Pending: install `0.1.3h`, run `bulk-test` and check
  `align_ok`/`canary_ok`, then load the EPG 395/2190 workload and the
  normal boot.

## [0.1.3g] — 2026-11-30 — 🧪 crash canaries and stacks

**Status:** built, packaged and uploaded; console validation pending.
**Package:** `kodi-ps4-0.1.3g.pkg` (857 MB, SHA-256
`8c9e59b1e791f40199b80b6ce13255654a772177c319e09cea1f334705a46241`).
**Fallback:** `kodi-ps4-0.1.3b.pkg`. `0.1.3f` is superseded.

### Added

- `PS4CrashLogStack()` appends a bounded unwinder backtrace to
  `/data/kodi-ps4/crash.log` from normal (non-signal) contexts.
- `PS4BulkMemory` now logs the expected/actual canary value and a stack
  on corruption, and appends a stack on final allocation failure and on
  a failed direct self-test.
- `PS4SafetyCanaryCheck()` appends a stack on a canary mismatch.
- Crash bundle `build/logs-crash-20261130-2053/` with `kodi.log`,
  `crash.log`, `mem.log`, `thread.log`, `mem-map.log`, coredump,
  `SUMMARY.md` and `SYMBOLS.md`.
- `scripts/crash-summary.py` resolves crash addresses by subtracting the
  `0x400000` load base and falls back to `nm` when DWARF is absent.
- `scripts/package-core.sh` archives the matching ELF and `.nm` under
  `build/symbols/` for every package, so a crash can be symbolized later.

### Evidence

- The current crash is still the old `0.1.3b` session: SIGSEGV
  `rip=0x16d370f` (runtime; link `0x12d370f`), `bt=0x5763b2/0x576d61`,
  coredump `BREW99998_1796082726`; flex 179,200 KB → 3,072 KB; direct
  ~4.5 GB.
- The 0.1.3b ELF was recovered from the PKG and is stripped.  Its code at
  link `0x12d36f0` is an exception cleanup landing pad with `rbp=2`;
  `bt[00]`/`bt[01]` minus `0x400000` resolve to `PS4CrashWrite`/
  `PS4CrashHandler`, confirming the base.  The previous direct mapping to
  `mitchell_decode` (FBNeo) was a false positive: the fault is a secondary
  unwind fault after flex exhaustion, not a game-client crash.
- `build/logs-crash-20261130-2140/` is the same session: `crash.log`
  unchanged (159 entries, 20:52), no `PS4RUNTIME`/`PS4BULK`/`perf.log`.
- Root cause from the existing `alloc-fail` stack: the first failure is a
  6 MB `std::string::push_back` during the IPTV Simple EPG parse at
  `flex=3072KB`; the nearest symbol is
  `iptvsimple::data::EpgEntry::ParseXmltvNsEpisodeNumberInfo` (that
  function uses `substr`, so the `push_back` may be an inlined caller).
  It is `operator new`, not `PS4BulkAlloc`, so the Fase A hybrid
  allocator does not move it to direct memory.  The `0004-bounded-parse-
  error.patch` covers `GetParseErrorString`; this is a different EPG path.
  Action: cap/reserve the EPG string or route large `operator new` to
  direct with a tagged free path; validate 395/2190 channels.
- `mem-canary`, `thread-canary`, `crash-handler` and `hang-watchdog`
  were active; `thread.log` has 21,823 canary/guard lines and
  `crash.log` contains `uc-caller`, `uc-stack` and `uc-scan`.
- `PS4STACK canary-fail` is 0 because the release build keeps
  `PS4_STACK_CANARY=OFF`; `0.1.3g` adds allocator/safety stacks without
  a full diagnostic reconfiguration.

### Pending

- Install `0.1.3g`, run `bulk-test`, reproduce a crash with
  `crash-handler` enabled and collect `PS4STACK`/`bulk-canary` stacks.

## [0.1.3f] — 2026-11-30 — 🧪 Phase A runtime

**Status:** built, packaged and uploaded; console validation pending.
**Package:** `kodi-ps4-0.1.3f.pkg` (857 MB, SHA-256
`bef76518afec3078bff8009b1f3e461294eef4512ab951bcf4572e131f39add3`).
**Fallback:** `kodi-ps4-0.1.3b.pkg`.

### Added

- `PS4Runtime`: start/stop, hardware profile summary, feature flags and
  orderly subsystem initialisation.
- `PS4BulkMemory`: hybrid flexible/direct allocator with per-allocation
  header and canary, P0-P5 domains, pressure-aware `AUTO` routing,
  `FLEX`/`DIRECT`/`GPU_READ`/`TRANSIENT` flags, direct-memory fallback
  and `PS4BULK` diagnostics. Direct mappings try 2 MiB first and retry
  with 64 KiB if the kernel rejects it.
- `PS4Perf`: TSC calibration, per-path samples, p95 estimate, overrun
  counters and `/data/kodi-ps4/perf.log`.
- `PS4Safety`: overflow-safe range checks, opt-in canaries and a
  cooperative heartbeat.
- Startup self-test (`/data/kodi-ps4/bulk-test` or `PS4_BULK_TEST=1`):
  64 MiB direct + 1 MiB flexible, verifies payload and reports
  `direct_ok` so a silent fallback to flex is visible.

### Changed

- `PS4BulkAlloc`/`PS4BulkResize`/`PS4BulkFree` now route through the
  new allocator. They stay on `FLEX` by default so PVR/EPG and add-on
  behaviour does not change before console validation; `AUTO` is
  enabled with `/data/kodi-ps4/bulk-auto` or `PS4_BULK_AUTO=1`.
- `PS4_RUNTIME=0` disables telemetry/safety; the allocator remains
  available. `PS4Runtime` is started before the memory canary and the
  hardware profile is logged after the early probe.
- `/data/kodi-ps4/perf.log` is appended on shutdown, independent of the
  main log file.

### Evidence

- `build/logs-current/` (2026-11-30 20:53) is still the old `0.1.3b`
  session: `flex` falls from 179,200 KB to 3,072 KB while `direct`
  stays at ~4.5 GB free; `texture-defer flex=1-6 MB`; SIGSEGV
  `rip=0x16d370f` with coredump `BREW99998_1796082726`.
- No `PS4RUNTIME`, `PS4BULK` or `perf.log` in those logs confirms that
  `0.1.3f` was not running.

### Pending

- Install `0.1.3f`, run the self-test and collect `PS4BULK`,
  `perf.log`, `mem.log` and `kodi.log`.
- Phase B: direct block cache/segments, per-domain flex caps,
  `PS4_DOMAIN_*`, PVR/EPG and Python `AUTO` integration.

## [0.1.3] — 2026-11-30

**Status:** validated on console 2026-11-30 (15:30–15:34).
**Package:** `kodi-ps4-0.1.3.pkg` (`APP_VER` `0.1.3`).
**Source snapshot:** `v0.1.3-alpha1` (code-only GitHub release; no Kodi
source and no binary is uploaded there). The package is distributed
separately.

### Fixed

- Embedded CPython 3.14.6 now uses a complete 2-byte `wchar_t` shim set.
  Kodi's C++/libc is 4-byte, but CPython and Python add-ons are 2-byte;
  the missing conversions (`wcscpy`, `wcscmp`, `wcsftime`, `mbstowcs`,
  `mbrtowc`, `wcrtomb`, `wcsrtombs`, …) called the 4-byte libc and
  corrupted the heap. Python add-ons could die before their first line.
  The full table and ABI rules are in `docs/PS4-WCHAR-ABI.md`.
- The crash handler now reads the FreeBSD `mcontext` (`mc[23]` for RIP,
  `mc[26]` for RSP), dumps `mc[0..31]` and scans the faulting stack.
  Previous `rip=0xf0` reports were a diagnostic artifact.
- `pvr.iptvsimple` was audited as a static add-on: it contains no
  wide-character symbols and does not inject a 2-byte `wcs*` into the
  4-byte Kodi executable. Weather and other Python add-ons use CPython
  and are covered by the shim table.

### Changed

- The embedded interpreter runs with `PYTHONDONTWRITEBYTECODE=1`. The
  CPython `.pyc` writer can corrupt the heap on the Orbis allocator
  (`free`/`marshal`); disabling the cache avoids the crash. Add-ons
  recompile from source when imported. This is a workaround until the
  root cause is fixed.
- Release packages build the release series only. The opt-in memory
  canary and allocation trace are disabled by default and produce no
  output unless their switch is set; the full diagnostic series remains
  in `port/diag/` and is not published.
- The code-only GitHub snapshot is tagged `v0.1.3-alpha1`; the binary
  package keeps the numeric release version `0.1.3`. Development letter
  suffixes remain validation builds.

### Known limitations

- 720p live streams can still end in `PS4 live … flushing` on some
  sources.
- Audio can hit `PORT_FULL` after repeated channel changes; the
  single-port redesign is pending.
- The full binary add-on matrix (`inputstream.adaptive`, DRM/Widevine,
  visualizations, screensavers) is not yet part of the validation
  result.

### Validation build

`0.1.2ai` is the development build used to validate the CPython shims:
SHA-256 `93b6bb0041991c6270c653e3d5df48512b99b5d3fccd9582f868e6c30f455418`,
615,383,040 bytes. `libpython3.14.a` has 25 `_Py_ps4_*` symbols and zero
unresolved wide references (`wcs*`/`wmem*`/`mb*`). `0.1.2aj` (SHA-256
`fcdb0a2d2334b78ef107adde46e643f426c439adc919ecf21616f6fccfc186fe`,
615,383,040 bytes) adds the `PYTHONDONTWRITEBYTECODE=1` workaround and
was validated on console (double probe, `script.logviewer`, Weather and
PVR). Package `0.1.3` is built from `port/` with both Python environment
variables: SHA-256
`0fd3880a364b2c89db54b69e08ae47d22243e6cd5d2b31b698fabec94b4cd8c8`,
615,317,504 bytes, `APP_VER`/`VERSION` `0.1.3`, `pkg_validate` OK and
`privacy: OK (core-stage)`. The source-only snapshot is
`v0.1.3-alpha1`.

Console validation: probe `alpha1A`/`alpha1B` completed `start` →
imports → `get_content` → `window setText`; `script.logviewer` twice
completed `get_content` → `window setText`; Weather loaded
`MyWeather.xml`; PVR loaded 370 channels, `PVR Manager: Started` and
`MyPVRGuide.xml`. Kodi stayed alive and `crash.log` has no new entries
after 14:12:40.

### Privacy

No telemetry, accounts or user identifiers. The package is generic and
contains no M3U/EPG lists, logos, provider URLs, credentials, console
IP/MAC addresses or user paths. See `PRIVACY.md`; the release checklist
is in `docs/RELEASE-0.1.3.md`.

> **Estado 2026-11-29 — `0.1.2ae` (dev).** 🟢 `0.1.2b` es el fallback
> estable. 🧪 `0.1.2ae` (**c9bf6dee…**, 615.383.040 bytes) fue el
> candidato de esa ronda: `fix_sps=1` por defecto (Videodec2 con
> `num_ref_frames` alto), reintento de puerto MAIN de audio tras
> `PORT_FULL` y marca de tiempo en `crash.log`. Mantiene lo de
> `0.1.2ac`/`0.1.2ad`: UPnP por NetCtl, keep-alive de curl, redirects
> de HLS manuales, backports de `FillBuffer`/audio close/probe abort,
> `Get`/`Stat` nativos y el gestor orgánico por dominios. Construido,
> `pkg_validate` OK y subido a `/user/data/pkg`, FPKGi y `/data/pkg`;
> pendiente de probar. Limpieza: consola/dist conservan solo `b`,
> `0.1.2ad` y `0.1.2ae` (más el genérico en `dist/`); `0.1.2ac` y
> anteriores borrados.
>
> **Histórico 2026-11-29 — `0.1.2z`.** 🧪 `0.1.2z`
> (**b6a0e990…**, 615.383.040 bytes) intentó `TCP_MAXSEG=1400` antes
> del connect (falló con `EINVAL`), compartió el puerto MAIN de audio
> con refcount e índices 0..3 y añadió `!PS4IsBusy()` al restore de
> Home. El audio abrió `shared=true`; el TLS siguió en 5 s.
>
> **Histórico 2026-11-29 — `0.1.2y`.** 🧪 `0.1.2y`
> (**061bd0ec…**, 615.383.040 bytes) añadió `PS4BusyBegin/End` para que
> el watchdog no mate instalaciones largas, `home-restore-after-error`
> y guard por defecto 64 MB para la EPG. Weather instaló sin SIGALRM;
> el log reveló `PORT_FULL` de audio y la espera de `ServerHello`.
>
> **Histórico 2026-11-29 — `0.1.2x`.** 🧪 `0.1.2x`
> (**71090d41…**, 615.383.040 bytes) reintentó `PreviousWindow()` 3 s
> después del modal, convirtió el watchdog en no destructivo y dejó
> `SIGALRM` solo tras 20 s sin heartbeats. El log de `x` demostró que
> la ventana activa era Home (`10000`), no fullscreen; el negro/lentitud
> era `PS4MemoryReleaseForPlayback` liberando Home.
>
> **Histórico 2026-11-29 — `0.1.2w`.** 🧪 `0.1.2w`
> (**d79e66fe…**, 615.383.040 bytes) pidió un frame forzado desde el
> watchdog, cerró el modal con `Close(true)`, ejecutó
> `CloseInternalModalDialogs(true)` antes de Home y limpió
> `SetVideoRender(false)` después de `UnInit`. No resolvió el negro:
> el problema era la ventana de vídeo sin reproductor y el `SIGALRM`
> prematuro, no el present.
>
> **Histórico 2026-11-29 — `0.1.2v`.** 🧪 `0.1.2v`
> (**2d605f92…**, 615.383.040 bytes) añadió a `u` el P0.2b del negro
> que no repinta. `u` confirmó `hang-gui-no-present` con heartbeat vivo
> y el O sonando, pero `Render` no presentaba. `v` exige
> `WINDOW_FULLSCREEN_VIDEO` para el dirty-skip, limpia
> `SetVideoRender(false)` + `MarkDirty` desde el watchdog al cerrar el
> modal/Home y añade heartbeat de `Render`; no resolvió el present
> (`hang-render-no-present`).
>
> **Histórico 2026-11-29 — `0.1.2u`.** 🧪 `0.1.2u`
> (**5f2f07a8…**, 615.383.040 bytes) añadió a `s` el P0.2 del canal
> muerto/GUI
> (heartbeat de `FrameMove`, watchdog con reloj de pared, cierre de
> modal + `MarkDirty`, `SetVideoRender(false)` al mostrar el error y
> exclusión de modales del dirty-skip). Construido desde `port/diag`,
> `pkg_validate` OK y subido a `/user/data/pkg` y FPKGi; **pendiente
> de la prueba del canal muerto**. `0.1.2t` solo añade el refresco del
> presupuesto antes del bulk. No se promociona nada hasta validar `u`.
> `0.1.2s` (**36a09177…**) cargó PVR/EPG pero el canal muerto dejó la
> GUI negra y SIGABRT; queda como rollback de la ronda. `0.1.2j`
> **b5c715fc…** crasheó el 28/11 a las 22:25:53 (guía, `alloc-fail` de
> 6 MiB); `0.1.2k` mitigó la copia del XMLTV; `l`–`r` son iteraciones
> internas superseded. Detalle:
> `docs/sessions/2026-11-29-s-crash.md`,
> `docs/sessions/2026-11-29-epg-memoria.md`,
> `docs/PLAN-2026-11-29-MEMORIA-EPG.md` y
> `docs/sessions/2026-11-28-crash-dev-7dc7.md` §25–§26.

> **Histórico 2026-11-29 — `0.1.2s`.** 🧪 `0.1.2s`
> (**36a09177…**, 615.383.040 bytes) fue el
> candidato actual, construido desde `port/diag` (`SLIM_PKG=0`),
> validado con `pkg_validate` y subido a `/user/data/pkg` y FPKGi.
> Incluye `0.1.2k` (fix `0004`) y el rediseño de memoria: presupuesto
> dinámico `PS4MemoryLoadBudget` (guard/share, sin topes fijos de
> 64/16 MB), snapshot atómico refrescado por el guard, `PS4BulkAlloc`
> con mapping flexible + guardas `PROT_NONE` + canary, gzip/xz
> estrictos, caché EPG atómica, reintento de EPG diferida y overflow de
> curl por instancia. **Probado en consola el 29/11**: PVR/EPG
> cargaron, pero un canal muerto dejó la GUI negra y terminó en
> `SIGABRT` (sin `alloc-fail`/bulk/budget); no se promociona. `0.1.2t`
> solo añade el refresco del presupuesto antes del bulk y tampoco
> corrige ese hang. `0.1.2j`
> **b5c715fc…** crasheó el 28/11 a las 22:25:53 (guía, `alloc-fail` de
> 6 MiB); `0.1.2k` mitigó la copia del XMLTV; `l`–`r` son iteraciones
> internas superseded. Detalle:
> `docs/sessions/2026-11-29-epg-memoria.md`,
> `docs/PLAN-2026-11-29-MEMORIA-EPG.md` y
> `docs/sessions/2026-11-28-crash-dev-7dc7.md` §25–§26.

> **Histórico 2026-11-29 (antes de `s`).** 🟢 `0.1.2b` es el
> fallback estable instalable. 🧪 `0.1.2k` (**f86d190f…**,
> 615.251.968 bytes) era el candidato; `/user/data/pkg` y FPKGi tienen
> la copia completa y el `app.json` de la consola apunta a
> `kodi-ps4-0.1.2k.pkg`. Incluye todo `0.1.2j`
> (serialización multi-PVR, reserva/guard, atlas R8, Home
> `FreeResources(false)`, aborto del canal muerto y watchdog) y añade
> `0004-bounded-parse-error.patch`, que acota `GetParseErrorString` a
> una ventana de 4 KB para no copiar los 4,86 MB del XMLTV cuando falla
> el parseo. `0.1.2j` **b5c715fc…** crasheó el 28/11 a las 22:25:53 al
> recorrer la guía (`alloc-fail` de 6 MiB con `flex=3072KB`); no se
> promociona. 🧪 `0.1.2g-dev`
> **d65dca1d…** con **dos** PVR crashea con el cap efectivo (`[2]=0x8`);
> con **una sola** instancia (370 o 2190) arranca, carga el PVR y sube
> texto R8. El 2190 solo funciona; el crash es la **concurrencia** de
> las dos cargas TLS/PVR, no la lista. Con vídeo local 1080p60 + PVR
> 2190/EPG se agota el flex (3 MB; falla una asignación de 6 MB) y
> crashea un hilo PVR; el vídeo iba a 59,9 fps. No es renderer. ⛔
> `0.1.2f-dev` **7dc70a40…** crasheó con el cap antiguo; el prod
> `0.1.2f` **aa29777c…** lleva el mismo cap y no es instalable. 🧪
> `0.1.2e` pierde palabras en submenús. No se publica nada sin la prueba
> en consola. Detalle:
> `docs/sessions/2026-11-28-crash-dev-7dc7.md` §17–§18.

## 0.1.2ae (2026-11-29)

🧪 Dev `0.1.2ae` construido desde `port/diag`, `pkg_validate` OK.
Vídeo 720p, zapping y diagnóstico:

- `kodi-ps4-0.1.2ae.pkg`: 615.383.040 bytes, SHA256
  `c9bf6dee6e793df37255ea3aa79ea70864cc9b7cc6492f262c1d2c4fdf16c0f3`.
- **`fix_sps=1` por defecto**: Videodec2 se quedaba en audio cuando el
  SPS declara `num_ref_frames > 1` (canal 720p de `panel.tvstream.cl`,
  refs=5). Con el rewrite se crean FBO/planos 1280x720 y el vídeo
  pinta. Opt-out `/data/kodi-ps4/videodec2-sps-off`; el marcador
  `videodec2-sps` puede forzar 0/1.
- **Audio `PORT_FULL`**: tras ciclos rápidos de play/stop,
  `sceAudioOutClose` libera el índice MAIN de forma asíncrona y
  `sceAudioOutOpen` devolvía `0x80260005`. `PS4AudioSink::Initialize`
  reintenta hasta 1 s (20 ms por intento) soltando el mutex.
- **`crash.log` con `t=<epoch>`**: cada entrada lleva marca de tiempo
  para poder fechar SIGABRT/SIGALRM.
- Batería 23:14–23:19 (`0.1.2ad`): Mega y 720p con vídeo, redirectores
  `dps`/`rudo` abriendo con hop 0/1, 2731 `guard-exit status=ok`, cero
  canary corrupto, `guard=106496KB` con vídeo.

## 0.1.2ad (2026-11-29)

🧪 Dev `0.1.2ad` construido desde `port/diag`, `pkg_validate` OK.
Backports de upstream master (29/11):

- `kodi-ps4-0.1.2ad.pkg`: 615.383.040 bytes, SHA256
  `e5c0e813167cecb18fe0790c790ae129b500d4305d801202d4230806f7ce9061`.
- `7faa602139` CurlFile: si `curl_multi_timeout()` devuelve 0, llamar a
  `multi_perform` sin esperar 200 ms en `select()`; libcurl puede tener
  datos HTTP/2 ya leídos que `select()` no ve. Afecta a `FillBuffer`,
  `Stat`/`Open` de add-ons y HLS.
- `754f0f6df7` VideoPlayerAudio: `AbortAddPackets()` antes de parar el
  hilo de audio, para no esperar el timeout de add-data con un sink
  atascado al cerrar.
- `0d063b9325` demuxer probe abort: `CDVDInputStream::Aborted()` se
  consulta para cualquier input; un stop ya no bloquea `StopThread()`
  hasta 30 s.
- Sin cambios de dependencias: FFmpeg sigue en 9.0.2 y curl en 8.20.0
  (master usa 9.1/8.23.0; el salto se hará con el árbol reconstruible).
- Prueba: canal con 302, cierre de reproducción y `Playback failed` sin
  bloqueo de 30 s.

## 0.1.2ac (2026-11-29)

🧪 Dev `0.1.2ac` construido desde `port/diag`, `pkg_validate` OK.
UPnP, keep-alive de curl y redirects de HLS:

- `kodi-ps4-0.1.2ac.pkg`: 615.383.040 bytes, SHA256
  `a4b768c1bb9c3102a9c357dc811cb9017ef0b7ada7e3d547c12e891e2c05fa05`.
- UPnP: `NPT_NetworkInterface::GetNetworkInterfaces` en Orbis usa
  `sceNetCtlGetInfo` (IP, máscara, MAC y `eth0`/`wlan0`) en vez de
  `getifaddrs`, que devolvía `EPROTONOSUPPORT` (`-20743`) y dejaba el
  control point a medias. `CUPnP::StartServer` falla limpio si
  `AddDevice` no arranca (suelta el device y devuelve `false`).
- curl: `CURLOPT_MAXAGE_CONN=20` para no reutilizar conexiones
  keep-alive muertas. Los `Stat` de la instalación de Weather
  esperaban 30 s con `flags=REUSED,TIMEOUT` y bloqueaban el hilo
  principal.
- HLS: redirect manual en `ps4http.c` (301/302/303/307/308, máximo 5
  saltos, conexión nueva por salto, `Location` resuelto en absoluto/
  relativo), auto-redirect de `libSceHttp` desactivado, timeouts
  8/15/20 s y `ms=`/`errno` por fase.
- Solo se recompiló `ps4http.o` y se reemplazó en `libavformat.a`
  (backup `libavformat.a.bak-20261129-215714`); parche 019 regenerado
  y verificado byte a byte sobre 9.0.2.
- Prueba: canales con 302 (`redirector.dps.live`,
  `redirector.rudo.live`), UPnP/DLNA sin SIGBUS y Weather sin 30 s de
  bloqueo.

## 0.1.2ab (2026-11-29)

🧪 Dev `0.1.2ab` construido desde `port/diag`, `pkg_validate` OK.
Gestor orgánico de recursos y cruce con Kodi:

- `kodi-ps4-0.1.2ab.pkg`: 615.383.040 bytes, SHA256
  `312123fded66cfa5eb124ff2f67e59d15b9ef99d7e7607190f73a4b20cc41302`.
- `PS4ResourceManager`: dominios `CORE/GUI/EPG/NETWORK/TEXTURE/DECODER/
  PYTHON/ADDON/CACHE`; guard dinámico (sistema `max(config, flex/8)` +
  red 8 MB + vídeo 64 MB + addon 32 MB); presupuesto por demanda EWMA
  con suelos; el decoder manda con vídeo.
- Camino caliente: **una carga atómica de 64 bits** (budget bajo 32,
  available alto 32) + comparaciones; sin malloc/lock/strstr después
  del primer tag (`thread_local`). Denegación refresca una vez y
  devuelve 0; nunca `bad_alloc`.
- `PS4BulkAlloc` registra dominio/used y lo libera; `Home` no se libera
  si es la ventana activa; `PS4RES` cada 5 s en `mem.log`.
- `VideoPlayer::OpenFile/CloseFile` marcan `BeginVideo/EndVideo`;
  `CAddonInstallJob::DoWork` marca `BeginAddon/EndAddon`.
- `docs/KODI-RESOURCE-MATRIX.md`, `docs/PS4-NATIVE-LIBRARIES.md` y
  `docs/ps4-native-libs.json`; checker `scripts/check-ps4-native-libs.py`.
- Prueba: EPG/Weather/vídeo con `PS4RES` y sin `deny` repetidos; el
  hot path debe ser una carga + `lock add`, verificado con objdump/REA.

## 0.1.2aa (2026-11-29)

🧪 Dev `0.1.2aa` construido desde `port/diag`, `pkg_validate` OK.
Primer backend HTTP nativo para el camino pequeño de Kodi:

- `kodi-ps4-0.1.2aa.pkg`: 615.383.040 bytes, SHA256
  `5d14538771696f51258e463f270413399696e8f5ecf488181af8a96126ce1574`.
- `PS4NativeHttp.h` + `NativeHttpRequest`: `sceHttpCreateTemplate`,
  `sceHttpsSetSslCallback`, `sceHttpCreateConnectionWithURL`,
  `sceHttpSendRequest`, `sceHttpReadData`, estado y content-length.
- `CCurlFile::Get` y `CCurlFile::Stat` usan el backend nativo para
  HTTP(S) sin cabeceras/cookies/auth/proxy/POST y con URL limpia;
  fallback a libcurl en error, 3xx/404, tamaño >64 MB o petición
  especial. HLS/vídeo siguen en libcurl.
- Logs nuevos: `PS4NATIVE get ok/fallback`, `PS4NATIVE stat ok/404/fallback`,
  `PS4NATIVE http HEAD/GET ... ms=`.
- A/B: `/data/kodi-ps4/native-http-off` desactiva el backend; por
  defecto está activo.
- Superseded por `0.1.2ab` (gestor orgánico).

## 0.1.2z (2026-11-29)

🧪 Dev `0.1.2z` construido desde `port/diag`, `pkg_validate` OK.

- `kodi-ps4-0.1.2z.pkg`: 615.383.040 bytes, SHA256
  `b6a0e9904f023ef65a1d0f8011b6dfe985e0a3fbe337f987bb4564fdcdd2057e`.
- Red: `TCP_MAXSEG=1400` antes del connect en `PS4OpenSocket`, con
  override `net-mss` (`PS4_NET_MSS`, 0 desactiva). La traza de `y`
  mostró `ClientHello` 512 B, `ServerHello` +5,13 s y verificación
  10–15 ms; el socket nacía con MSS 536.
- Audio: `PS4AudioSink` prueba índices 0..3 del puerto MAIN, comparte
  el primer handle del mismo formato con refcount y serializa
  `sceAudioOutOutput`; el error de `y` era `0x80260005` (`PORT_FULL`).
- Home: `home-restore-after-error` comprueba `!PS4IsBusy()`.
- Prueba: `ServerHello` <1 s, audio sin `PORT_FULL`, Home tras el
  modal y Weather sin SIGALRM. La EPG necesita `epgUrl` configurada.

## 0.1.2y (2026-11-29)

🧪 Dev `0.1.2y` construido desde `port/diag`, `pkg_validate` OK.
Estabiliza memoria/watchdog y prepara la traza de red:

- `kodi-ps4-0.1.2y.pkg`: 615.383.040 bytes, SHA256
  `061bd0eccef961d0ccf073b76882f2c0c61528f87f9be84a656f1721b689e0d4`.
- `PS4BusyBegin/End`: `CAddonInstallJob::DoWork` marca la instalación
  como busy; el watchdog registra `stall-busy` y no cierra modales ni
  manda `SIGALRM` mientras dura.
- `home-restore-after-error`: si `PS4MemoryReleaseForPlayback` liberó
  Home y no hay reproducción ni modal, `FrameMove` reasigna Home
  (`AllocResources(false)`) y marca dirty.
- Guard por defecto 64 MB (configurable por `memory-guard-mb`), para
  que `(flex - guard) * share` no quede en 0 con `flex` 96–100 MB.
- Evidencia REA: `CAddonInstallJob::DoWork` llama a `PS4BusyBegin/End`;
  `CApplication::FrameMove` llama a `PS4HomeResourcesReleased`,
  `PS4ClearHomeResourcesReleased` y `MarkDirty`; `HangWatchdogThread`
  conserva `pthread_kill` solo tras el chequeo de 20 s y añade
  `stall-busy`.
- Prueba: canal muerto + O, instalar Weather y cargar EPG. En `mem.log`
  deben aparecer `playback-cleanup active=10000`, `stall-busy` durante
  la instalación y `home-restore-after-error`; la EPG no debe quedar en
  “no memory budget”.

## 0.1.2x (2026-11-29)

🧪 Dev `0.1.2x` construido desde `port/diag`, `pkg_validate` OK.
Corrige el negro de `w` y el `SIGALRM` prematuro:

- `kodi-ps4-0.1.2x.pkg`: 615.383.040 bytes, SHA256
  `71090d419209f4f8b5089d969fb33e650daf92f0047f8bcef2a61e541ae5cdbf`.
- `CApplication::FrameMove`: si no hay vídeo/audio, la ventana activa
  es `WINDOW_FULLSCREEN_VIDEO` y no hay modal visible durante 3 s,
  ejecuta `PreviousWindow()` + `SetVideoRender(false)` + `MarkDirty()`
  (`fullscreen-restore-after-error`). Es la retry que faltaba cuando
  `PlaybackCleanup()` chocaba con el modal de error.
- Watchdog: a los 10 s sin present solo pide un frame
  (`stall-gui-idle active=<id>`); a los 3 s sin present cierra el modal
  y activa Home (`stall-redraw-no-present`); a los 5 s registra
  `stall-recover-failed`. El `SIGALRM` queda solo para 20 s sin los dos
  heartbeats (`hang-main-blocked`), no para un GUI idle.
- Diagnóstico `playback-cleanup active=<id> playing=<0/1> video=<0/1>
  modal=<0/1>` para confirmar la ventana activa en la próxima prueba.
- Evidencia REA: `FrameMove` en `0x10e640` compara con `0x2ee5` y
  `0x2dc6c0` y llama a `PreviousWindow`/`MarkDirty`;
  `HangWatchdogThread` en `0x17a900` usa 10/3/5/20 s y un solo
  `pthread_kill` detrás del chequeo de 20 s.
- Prueba: canal muerto `gem-nsw.m3u8`, esperar «Playback failed»,
  pulsar O y comprobar que vuelve Home/PVR y sigue presentando; luego
  un canal estable + EPG.

## 0.1.2w (2026-11-29)

🧪 Dev `0.1.2w` construido desde `port/diag`, `pkg_validate` OK y
subido a `/user/data/pkg` y FPKGi. Corrige el `hang-render-no-present`
de `v`:

- `kodi-ps4-0.1.2w.pkg`: 615.383.040 bytes, SHA256
  `d79e66fe3a914b33a08c50a617e3163917e47715bf65a3775c44d6ee9faa64a9`.
- `PS4RequestGuiRedraw`/`PS4ConsumeGuiRedraw`: el watchdog pide un
  frame; `FrameMove` hace `SetVideoRender(false)` + `MarkDirty()` y
  `m_skipGuiRender=false` antes del dirty-skip.
- El modal del watchdog se cierra con `Close(true)` y Home ejecuta
  `CloseInternalModalDialogs(true)` antes de `ActivateWindow`.
- `CVideoPlayer::CloseFile` vuelve a `SetVideoRender(false)` después
  de `m_renderManager.UnInit` (UnInit podía reactivar la capa de vídeo).
- Prueba: canal muerto `gem-nsw.m3u8`, O y canal estable. Si sigue
  `hang-render-no-present`, el siguiente punto es
  `PresentRenderImpl(false)`/`hasRendered` y el timeout de
  `glFinish`/flip.

## 0.1.2v (2026-11-29)

🧪 Dev `0.1.2v` construido desde `port/diag`, `pkg_validate` OK y
subido a `/user/data/pkg` y FPKGi. Corrige el negro de `u`:

- `kodi-ps4-0.1.2v.pkg`: 615.383.040 bytes, SHA256
  `2d605f92e2cfb9d8fe34450e5bfb5770ffef687d6d90f77a33f83301611e4223`.
- El dirty-skip solo aplica si la ventana activa es
  `WINDOW_FULLSCREEN_VIDEO`; Home/guide/PVR no se saltan por una
  bandera de vídeo obsoleta.
- `TMSG_GUI_CLOSE_MODAL_DIALOG` y la activación de Home desde el
  watchdog hacen `SetVideoRender(false)` + `MarkDirty()`; antes el
  modal cerraba pero el frame no se repintaba (O con sonido y negro).
- Heartbeat `PS4RenderHeartbeat`: el watchdog distingue
  `hang-render-no-present`, `hang-gui-no-render` y
  `hang-main-blocked`; logs `watchdog-close-modal`/
  `watchdog-activate-home`.
- Prueba: canal muerto `gem-nsw.m3u8`, pulsar O y comprobar que vuelve
  a Home y sigue presentando; repetir con un canal estable y vídeo
  local + EPG. Si sigue `hang-render-no-present`, el siguiente punto es
  `PresentRenderImpl`/`hasRendered` y el timeout de `glFinish`/flip.

## 0.1.2u (2026-11-29)

🧪 Dev `0.1.2u` construido desde `port/diag` (`APP_VER=0.1.2u`,
`SLIM_PKG=0`), validado con `pkg_validate` y subido a `/user/data/pkg`
y FPKGi. Es la corrección P0.2 del crash de `s`: el fallo no era de
memoria/EPG, sino el **canal muerto + GUI negra** tras el error de
demuxer (`max_frame 6184.80 ms`, sin `present`, watchdog/SIGABRT).

- `kodi-ps4-0.1.2u.pkg`: 615.383.040 bytes, SHA256
  `5f2f07a86bd5f5fbf6aaba748ac2634f0fd928ba711d088d7371834262396e0a`.
- `CApplication::FrameMove` publica un heartbeat; el watchdog lo usa
  para distinguir `hang-gui-no-present` de `hang-main-blocked` y ya
  mide con reloj de pared (`CurrentHostCounter`), no con el
  `steady_clock` de CPU de Orbis (el aviso de 10 s tardaba 40 s).
- El watchdog cierra el modal superior (`m_activeDialogs`) y hace
  `MarkDirty()` siempre; antes solo miraba la ventana activa y podía
  dejar el `DialogConfirm` de error sobre una pantalla negra.
- `CApplication::FrameMove` no se salta la GUI si hay un modal visible,
  y `GUI_MSG_PLAYBACK_ERROR` hace `SetVideoRender(false)` + `MarkDirty`
  antes de mostrar el diálogo. `CVideoPlayer::CloseFile` limpia
  `m_HasVideo`/`SetVideoRender(false)` antes de `UnInit` y deja fases
  `video-close-*`/`video-on-exit-*` en `mem.log`.
- Prueba pendiente: instalar `u`, abrir el canal muerto
  (`gem-nsw.m3u8`), comprobar que vuelve a Home en segundos y que la
  GUI sigue presentando; repetir con un canal estable y vídeo local +
  EPG. `s` queda como rollback; `0.1.2b` es el fallback.

## 0.1.2s (2026-11-29)

🧪 Dev `0.1.2s` construido desde `port/diag` (`APP_VER=0.1.2s`,
`SLIM_PKG=0`), validado con `pkg_validate` y subido a `/user/data/pkg`
y FPKGi. Es la primera build con el presupuesto de memoria dinámico y
las reservas paginadas; sustituye a `0.1.2l`–`r` (iteraciones internas).

- `kodi-ps4-0.1.2s.pkg`: 615.383.040 bytes, SHA256
  `36a09177cc2b8bb50d3db4c87dee39855ce7360c69c4f0c808c08b305dd8c038`.
- Sin topes fijos de 64 MB/16 MB: `PS4MemoryLoadBudget()` deriva el
  límite de `flex`, `memory-guard-mb` y `memory-load-share`
  (1..100 %, 50 por defecto). `PS4MemoryLoadLimit()` alimenta el
  `memlimit` de xz. El snapshot es un atómico refrescado por
  `Application::ProcessSlow` cada 2 s; el camino caliente no consulta
  el kernel.
- `PS4BulkAlloc/Resize/Free`: mapping flexible por páginas, guardas
  `PROT_NONE` a ambos lados, cabecera/canary por bloque, copia solo de
  bytes vivos y validación de cabecera/canary. Se usa en el scratch de
  gzip (`epg-gzip`) y en el overflow de `CCurlFile` (`curl-overflow`);
  estado `m_overflowBulk` por `CReadState`.
- Addon `0005-epg-cache-integrity.patch`: gzip exige
  `Z_STREAM_END`; xz exige `LZMA_STREAM_END` y respeta `memlimit`;
  lectura parcial se rechaza; caché `.tmp` por instancia + `RenameFile`
  solo con escritura completa; `bad_alloc`/`status_out_of_memory` se
  distinguen de XML inválido; la EPG diferida por memoria se reintenta
  a los 5 s.
- `CurlFile.cpp`: overflow presupuestado por el wrapper, `size_t` en
  todas las cuentas, sin truncamiento de `m_overflowSize`, y liberación
  correcta del bloque bulk (incluido el fallo de `inflateInit2`).
- Prueba 29/11 15:29–15:32: arranque, PVR 2190 y EPG 14 canales/927
  entradas OK. El canal `Chile@2` se estancó y el canal
  `All channels@-1` (`gem-nsw.m3u8`) falló el demuxer; tras
  `DialogConfirm`/`CloseFile` la GUI quedó negra (`max_frame
  6184.80 ms`, sin `present`) y el watchdog/SIGABRT llegó a las
  15:32:40. Sin `alloc-fail`, `PS4BulkAlloc`, `tail canary` ni
  `memory budget`: no es el camino de memoria/EPG. Evidencia:
  `build/logs-0.1.2s-crash-20261129/` y
  `docs/sessions/2026-11-29-s-crash.md`.
- **No promocionar `s`**: el pendiente es el teardown de canal
  muerto/GUI (P0.2 de `docs/PLAN-2026-11-29-MEMORIA-EPG.md`), no el
  presupuesto.
- `0.1.2t` construido después (615.383.040 bytes, SHA256
  `356335fff8eace48dd2e13b013fd66dbf0ae377c1c91a5124b0d2471dddda36c`)
  con el refresco del presupuesto antes del bulk; **no corrige el
  hang** y no se sube como candidato. `0.1.2b` sigue siendo el fallback.

## 0.1.2k (2026-11-28)

🧪 Dev `0.1.2k` construido desde `port/diag` (`APP_VER=0.1.2k`,
`SLIM_PKG=0`) y subido a `/user/data/pkg` y FPKGi el 29/11 para
corregir el crash de la guía PVR. Incluye todo
`0.1.2j` y añade
`port/addons/pvr.iptvsimple/0004-bounded-parse-error.patch`:
`GetParseErrorString()` copia solo una ventana de 4 KB alrededor del
offset, no el XMLTV completo. El fallo de 6 MiB del 22:25:53 era esa
copia (`size=6291456`, `flex=3072KB`); con el fix el error se registra
sin `bad_alloc`.

- `kodi-ps4-0.1.2k.pkg`: 615.251.968 bytes, SHA256
  `f86d190fda6bb09b4e2a829a908796d9970cb2aafb08054c6dba7e5131e8dba6`
  (`port/diag`, `SLIM_PKG=0`, `APP_VER=0.1.2k`).
- Prueba: instalar, recorrer la guía **Argentina → Armenia → Australia**,
  abrir/cerrar un canal y comprobar que no hay `alloc-fail` ni SIGABRT.
  Opcional: `/data/kodi-ps4/alloc-trace` y `/data/kodi-ps4/mem-map`
  para medir el consumo de iconos.
- `0.1.2j` queda como rollback; `0.1.2b` es el fallback. Producción
  `0.1.2` (solo números) tras validar en consola.

## 0.1.2j (2026-11-28)

🧪 Dev `0.1.2j` construido y subido el 28/11; **no promocionar**. El fix
del canal muerto funciona (aborta en ~0,2 s, sin bloqueo de 80 s), pero a
las 22:25:53 crasheó con `bad_alloc` al recorrer la guía PVR. Incluye
también `home->FreeResources(false)` para conservar el puntero/selección
de Home.

- `kodi-ps4-0.1.2j.pkg`: 615.251.968 bytes, SHA256
  `b5c715fc61a9fe549c4df44dca15ee17efd45fe6bef49349a4cb30f141c13e62`
  (`port/diag`, `SLIM_PKG=0`, `APP_VER=0.1.2j`).
- `0.1.2i` se retiró de la consola al subir `j`; quedan `0.1.2b`
  (fallback), `0.1.2h` (rollback) y `0.1.2j` (no promocionar). El
  siguiente candidato es `0.1.2k` con el fix de la copia de la EPG.
- Crash de la guía: `alloc-fail size=6291456 flex=3072KB`; el camino de
  error de la EPG (`GetParseErrorString`) copia los 4,86 MB del XMLTV y
  falla con 3 MB libres. Evidencia:
  `build/logs-crash-20261128-late/` y sesión §25. El siguiente dev
  (`0.1.2k`) debe limitar esa copia antes de promocionar.
- Si el puntero que falla es el del guide PVR, resetear `TV48.db` con las
  instancias activas; el fix de Home no toca esa ventana.
- Producción: `0.1.2` (solo números) tras validar.

## 0.1.2i (2026-11-28)

🧪 Dev `0.1.2i` construido y subido el 28/11; **pendiente de la prueba en
consola**. Corrige el bloqueo de GUI tras un canal muerto (TVN devuelve
HTTP 400 `protocol disabled`): al fallar el demuxer se aborta el input y
no se hace `Flush` del renderer si nunca hubo vídeo, para que Kodi vuelva
al menú en segundos en vez de quedarse 80 s sin procesar `O`.

- `kodi-ps4-0.1.2i.pkg`: 615.251.968 bytes, SHA256
  `4e37e8f99e3b7a1cd18fff8006e2b7381fa6caad35468d809fdae1b5e31a28fb`
  (`port/diag`, `SLIM_PKG=0`, `APP_VER=0.1.2i`).
- El canal TVN sigue muerto en el proveedor; no es un fallo del port.
- `0.1.2h` queda como build anterior instalada; `0.1.2b` es el fallback.
- Producción: `0.1.2` (solo números) tras validar.

## 0.1.2h (2026-11-28)

🧪 Dev `0.1.2h` construido y subido el 28/11; **pendiente de la prueba
en consola**. Es el candidato con los fixes de multi-PVR, memoria,
texto/imágenes y watchdog de pantalla negra. La producción será
**`0.1.2`** (solo números) tras la validación.

- `kodi-ps4-0.1.2h.pkg`: 615.251.968 bytes, SHA256
  `f6d90688…`
  (`port/diag`, `SLIM_PKG=0`, `APP_VER=0.1.2h`).
- Multi-PVR: `0002-serialize-instance-startup.patch` serializa
  `WebUtils::Check` + `ConnectionEstablished` y el reload.
- EPG: `0003-gzip-bulk-append.patch` hace el `append` de gzip en bloque.
- Memoria: `RESERVE_RELEASE_MAX=64 MiB`; guard libera heap a `<80 MB` y
  kernel a `<32 MB`; el image loader libera la reserva antes de aplazar.
- Texto: atlas inicial de 512 filas en PS4.
- Pantalla negra: watchdog de `glShimPresentCount()` con `SIGALRM`,
  cierre del modal atascado y vuelta a Home.
- Nombres: `0.1.2hd`, `0.1.2he` y `0.1.2hf` fueron un error (base con
  letra + sufijo); se declaran obsoletos y se borran de la consola. El
  esquema válido es producción numérica (`0.1.2`) y desarrollo con una
  letra final (`0.1.2h`, `0.1.2i`, …).
- Consola limpia: en `/user/data/pkg` y FPKGi quedan solo el fallback
  `0.1.2b` y el candidato `0.1.2h`. Se retiraron `0.1.2e`,
  `0.1.2f-dev/prod`, `0.1.2g-dev`, `0.1.2hd`, `0.1.2he` y `0.1.2hf`.
  `app.json` sigue apuntando a `0.1.2he` hasta instalar `0.1.2h`.

## 0.1.2g (2026-11-28)

🧪 Dev `d65dca1d…` construido, subido y probado en consola el 28/11.
Con **dos** PVR crashea con el cap efectivo (`[2]=0x8`); con **una**
instancia (370 o 2190) arranca, `PVR Manager: Started`, 9 atlas
`font alpha R8` y sin crash. La lista de 2190 sola quedó validada entre
las 18:32 y las 18:34; el crash es la **concurrencia** de las dos
cargas TLS/PVR, no la lista. El `TV48.db` conserva los canales viejos
tras cambiar de instancia; hay que resetear la base PVR o usar el grupo
`world`. No promocionar. Evidencia:
`build/logs-crash-20261128-1730/`, `-1820/`, `-1835/`, `-ab3/`,
`build/logs-pvr-20261128-1845/`, `build/rea-crash-20261128-1730.json`
y `docs/sessions/2026-11-28-crash-dev-7dc7.md` §8–§11.

- `kodi-ps4-0.1.2g-dev.pkg`: 615.251.968 bytes, SHA256
  `d65dca1dea36d6695d07dd081a63f6f66e939fe33f59359353624b600a01a2d2`
  (`port/diag`, `SLIM_PKG=0`, `APP_VER=0.1.2gd`).
- OpenSSL: el cap de `0.1.2f` se ejecutaba **antes** de la inicialización
  lazy de OpenSSL. El CRT de PS4 no ejecuta el `.init` de OpenSSL
  (`DT_INIT`/`_init` es un no-op) y `OPENSSL_cpuid_setup` no está en
  `.init_array`; el primer `curl_global_init` llamaba a
  `OPENSSL_init_crypto → ossl_init_base → OPENSSL_cpuid_setup` y
  reescribía `OPENSSL_ia32cap_P`. Fix:
  `OPENSSL_init_crypto(BASE_ONLY)` antes del cap, para que el cap sea la
  última escritura.
- Diagnóstico: se registra `OPENSSL_ia32cap_P[0..3]` tras el cap y tras
  `curl_global_init`; ambos valores deben coincidir y tener
  `[2] & 0x80120 == 0`.
- Memoria: vídeo local 1080p60 + PVR 2190/EPG agota el flex
  (`flex=3072KB`, falla una asignación de 6 MiB en el hilo PVR/EPG);
  el vídeo iba a 59,9 fps. No es renderer: resetear `TV48.db` con solo
  2190 y limitar EPG/logos. Evidencia:
  `build/logs-video-crash-20261128/`.
- Evidencia del crash de `7dc7`: `build/logs-crash-20261128/` y
  `docs/sessions/2026-11-28-crash-dev-7dc7.md`.
- Upstream: base 22.0 RC2 `d686683a55`; `Application.cpp` tiene 35
  commits de master (vídeo/library/OSD/Python) que no tocan el bloque
  PS4; no se aplica master en bloque.

## 0.1.2f (2026-11-27/28)

🧪 Iteración cerrada: el dev `7dc70a40…` se instaló y crasheó con el
cap antiguo; el prod `aa29777c…` no es instalable. El fix está en
`0.1.2g`. No instalar `37db0b9e…`/`d5c701b7…`.

- `kodi-ps4-0.1.2f-dev.pkg`: 615.251.968 bytes, SHA256
  `7dc70a401b250ce75cd74069088e035da57128ca6941fdb9741fa9335c9824ed`
  (asm + runtime cap; pendiente de instalar). El dev anterior
  `37db0b9e…` es ⛔ pre-runtime-cap.
- `kodi-ps4-0.1.2f-prod.pkg`: 401.473.536 bytes, SHA256
  `aa29777c20d8177ec89951553c6435cd2097372e7556204a7a5f4cddb9309f24`
  (slim, asm + runtime cap; pendiente de validar tras el dev). El prod
  anterior `d5c701b7…` es ⛔ pre-runtime-cap.

- Fuentes: el glshim sube **todos** los atlas `GL_ALPHA` que Kodi crea
  vacíos (cualquier tamaño) como **R8** en vez de RGBA8; el shader de
  fuente lee `.r` con `KODI_FONT_R8`. Los `GL_ALPHA` con píxeles
  (overlays/subtítulos) siguen en RGBA8 leyendo `.a`. El heap GNM estaba
  a 3 MB libres de 128 MB y los atlas de Ajustes no cabían; con R8
  cuestan 4× menos y los submenús recuperan el texto.
- `build/shaderbin` regenerado con las variantes de fuente R8 (464
  blobs).
- `CGLESTexture::SyncGPU()` implementa `glFinish()`: antes solo lo hacía
  `CGLTexture` (GL de escritorio), así que en PS4 la liberación de texturas
  no esperaba al frame enviado. Con el pipe cerrado se reactiva
  `FreeUnusedTextures()` y se añade un guard de GNM (<16 MB libres) que
  libera texturas GUI no usadas. La caché de disco (`Thumbnails/`,
  `Textures14.db`) no se toca: las imágenes se vuelven a subir cuando se
  necesitan.
- OpenSSL: los crashes de arranque de 0.1.2f caían en
  `ecp_nistz256_*` (`_montx`); el parche selectivo de 27 dispatch
  (`to_mont`/`mul_mont`/`sqr_mont`, `point_*`, `rsaz_512_*`,
  `bn_mul4x`/`bn_sqr8x`) **no bastó**. Se mantiene el asm x86-64 de PS4
  (AES/AVX) y se sincroniza
  `OPENSSL_ia32cap_P[2] &= ~0x80120` antes de PVR/TLS: anula
  AVX2/BMI2/ADX y conserva AES/AVX. El parche selectivo queda como
  segunda guarda; el fallback no-asm se descarta por rendimiento.
- Orbis: `inspect_native_exports` validó 12 libs (GNM/VideoOut/
  AudioOut/Pad/Net/SSL/HTTP/UserService/Sysmodule/SystemService/
  NetCtl/LncUtil); Kodi importa 106 símbolos `sce*` y los 106 están
  cubiertos por los stubs (0 missing).
- **dev** `0.1.2fd`: `port/diag`, media completa y trazas.
- **prod** `0.1.2f`: `port`, `SLIM_PKG=1` (sin test de Python, shaders
  GL de escritorio ni addons opcionales), memory guard en `debug`.
  Debe probarse sin `video-trace`/`mem-canary`.
- UPnP saneado: `upnpserver.xml` viejo apartado; UPnP apagado; el
  shim `getifaddrs` y la guarda de `AddCtrlPoint` incluidos.
- Perfiles: solo Master user; no hay perfiles adicionales.

## 0.1.2e (2026-11-27)

🟡 Subido como `kodi-ps4-0.1.2e-dev.pkg`; `0.1.2b-prod` es el estable
instalado. Pendiente de validar en consola.

- Canal dev/prod separado: `kodi-ps4-0.1.2b-prod.pkg` (estable,
  instalado) y `kodi-ps4-0.1.2e-dev.pkg` (candidato con las correcciones
  de etiqueta enfocada y UPnP). La build de ambos canales se hace con
  `scripts/package-variants.sh` (`port/diag` + `SLIM_PKG=0` para dev;
  `port` + `SLIM_PKG=1` para prod).

- UPnP: `NptConfig.h` define `NPT_CONFIG_HAVE_GETIFADDRS` para
  `__ORBIS__`/`TARGET_PS4`/`PS4`. Neptune deja de usar
  `ioctl(SIOCGIFCONF)` en PS4, que devuelve `ENOTTY` (`-20725` =
  `NPT_ERROR_BASE_UNIX - 25`), y pasa por el shim `getifaddrs` del
  port.
- UPnP: `CUPnP::CreateControlPoint()` comprueba `AddCtrlPoint()`; si
  falla, elimina el control point. `StartClient()`/`StartController()`
  no crean el browser/controller si el control point es nulo. Evita el
  SIGSEGV/SIGBUS del 2026-11-27 22:15.
- Incluye el reset de `DepthCulling` de 0.1.2d para la etiqueta
  enfocada de Ajustes.
- Crash recogido en `build/logs-20261127-221615-palabra-crash/`; el
  coredump `FGNM00012_1795828503` no es legible por FTP (550).

## 0.1.2d (2026-11-27)

🟡 Construido; subiendo a la consola; pendiente de validar.

- GUI: `CWinSystemPs4GLES::PresentRenderImpl()` vuelve a poner
  `DepthCulling::OFF` antes del swap. El estado de profundidad que deja
  la capa de vídeo ya no se arrastra al siguiente frame de GUI, donde la
  textura de foco (`Render(-1)`) tapaba la etiqueta de la categoría
  enfocada en Ajustes.
- No cambia la lógica, la lista de canales ni la UI de Kodi; es un
  reinicio de estado del renderer del port.
- Evidencia: en la captura, la fila enfocada es una barra cian sin
  texto; al mover el foco, la etiqueta desaparece y reaparece al salir
  del foco.
- Pendiente: instalar, abrir Ajustes y comprobar que la categoría
  enfocada muestra su palabra.

## 0.1.2c (2026-11-27) — ⛔ descartado, no publicado

Se construyó y se empezó a subir, pero se retiró antes de instalar. El
filtro de canales `[NO PUBLIC STREAM]` en `pvr.iptvsimple` se revirtió:
cambia el comportamiento del PVR y la regla del proyecto es no modificar
Kodi, su UI ni su lógica.

- **Juicio:** `WOWOWライブ`, `アニマックス` y `J SPORTS 1–4` no tienen
  URL en el M3U; el addon entrega literalmente `[NO PUBLIC STREAM]` y
  el canal no se puede reproducir. No es un 403, ni geobloqueo, ni un
  fallo del decoder.
- El negro posterior es un fallo de robustez del port: el
  `pvr-channel-info-timeout-job` bloquea ~18 s, la GUI se queda con
  pocos draws y el heap GNM baja a ~8 MB libres. Hay que corregir el
  manejo del fallo, no ocultar canales.
- El paquete 0.1.2c y el parche de addon se eliminaron; sigue instalado
  **0.1.2b**. El detalle queda en la sección 11 de
  `docs/sessions/2026-11-27-listado-2190-y-negro.md`.

## 0.1.2b (2026-11-27)

🟡 Construido y subido; pendiente de validar en consola.

- Audio: `PS4AudioSink` cierra el puerto `AudioOut` en su destructor y
  `CAESinkPS4::Deinitialize()` registra el cierre. Corrige la fuga que
  dejaba ocho puertos abiertos y hacía fallar la novena apertura con
  `0x80260005` (`PORT_FULL`), tras la cual la parada del canal se
  bloqueaba ~37 s (drenaje de audio y espera del hilo de vídeo).
- Diagnóstico: `build/logs-20261127-205618-freeze/` y sección 10 de
  `docs/sessions/2026-11-27-listado-2190-y-negro.md`.
- Pendiente: instalar, hacer diez cambios de canal con audio y verificar
  que la décima apertura no devuelve `0x80260005` y que la parada vuelve
  al rango normal (0–5 s), sin el bloqueo de 37 s.

## 0.1.2a (2026-11-27)

Alpha de la carga del listado global de 2190 canales y del repintado de la
GUI tras un fallo de reproducción. **Construido desde `port/diag`;
pendiente de validar en consola.**

- PVR: el cliente `world` descarga el M3U correcto (`playlist.m3u8`) desde
  la propia consola. 2190 entradas, 2186 canales únicos (4 duplicados
  nombre+URL colapsados por el índice único de `TV48.db`), 99 grupos y
  4745 pertenencias. `PVR Manager: Started` en ~2 min 37 s en el primer
  arranque y ~18–30 s con la base ya poblada.
- Presentación: `CWinSystemPs4GLES` declara `GetBufferAge() = 3` (el shim
  usa tres render targets GNM) y `PresentRender` respeta
  `rendered`/`videoLayer`, de modo que un frame sin GUI ni vídeo no rota a
  un buffer negro.
- Repintado: `CVideoPlayer::CloseFile()` invalida el GUI con `MarkDirty()`
  después de `CRenderManager::UnInit()`. Corrige la pantalla negra que
  quedaba tras un fallo de reproducción (HTTP 403 de Pluto TV) y el
  diálogo «Playback failed».
- Hilos: el canario de pila restaura la página `PROT_NONE` al salir, para
  que reutilizar un slot no encoja la pila 16 KiB por hilo.
- Segundo plano: `CWinSystemPs4GLES` consulta `sceSystemServiceGetStatus`
  y deja de presentar mientras el shell o una superposición del sistema
  está delante; al volver marca la GUI dirty. Mitiga el `CE-36329`
  observado con Kodi en segundo plano enviando flips a 60 fps.
- glshim: si el EOP de la GPU no llega a tiempo no se reutiliza el
  command buffer ni se libera el arena (se saltan frames hasta que la GPU
  retire el buffer); se invalida el FBO al redefinir una textura, se
  anuncia `GL_EXT_texture_format_BGRA8888`, se rechazan índices
  `0xFFFFFFFF` y el Makefile depende de los headers.
- Seguridad: `PingHost` ya no usa `system()` en PS4, `GetSetting` devuelve
  `nullptr` con log en vez de desreferenciar un `CSetting` nulo, el PVR
  comprueba la apertura de la base y no captura punteros de cliente en
  jobs asíncronos, y el launcher valida `[A-Z0-9]{9}`.
- **Brecha LAN confirmada y documentada**: con
  `services.esallinterfaces=true` el EventServer UDP 9777 ejecuta
  `RunScript` sin autenticación, y el FTP anónimo de GoldHEN permite
  subir el `.py`. Probado con un script inocuo. No se cambió la
  configuración de la consola; el usuario debe desactivar el control
  remoto desde otras interfaces y no exponer el FTP. Detalle en
  `docs/sessions/2026-11-27-ce-36329-inyeccion.md`.
- PKG `0.1.2a` generado y validado: 586 MB, SHA-256
  `e06fbdaab4e2a809e44038298b8b07ba68dab71d3ccb31dcdc9ad1c830aa3675`.
  Instalado en consola el 2026-11-27 23:03 UTC; pendiente de validar
  CE-36329, A/V y PVR.
- Memoria observada con el listado de 2190: `flex` mínimo ~51 MB, 126
  eventos de la guarda de 96 MB, GPU libre mínima ~34 MB; sin
  `alloc-fail` ni SIGSEGV nuevo. Sigue siendo el límite práctico con
  logos remotos.
- Pendiente: validar A/V y el repintado en consola, limpiar las 370 filas
  obsoletas del cliente PVR antiguo y promocionar `port/diag` a `port/`.

## 0.1.2-alpha1 (2026-11-25)

First alpha of the SD/live work. **Validated on console.**

- The SD/BT.601 channel (854x480, H.264, SMPTE 170M) uses the base
  YUV2RGB image shader, the source YUV matrix and the 896-pixel packed
  FBO; the separate primaries-conversion program is disabled.
- A/V startup anchors the clock to the audio actually in flight, not to
  the theoretical ActiveAE maximum (`GENERAL_RESYNC` ~-30 ms; initial
  error +23.6/-3.0 ms instead of +941.9 ms).
- Live playback uses audio-master clock feedback instead of changing the
  resample ratio; the periodic ±1 s oscillation is removed.
- Rebuffer recovery: if the presented video falls more than 2 s behind
  the clock, a watchdog flushes audio/video and re-runs the start sync
  (30 s cooldown).
- Calibration: 1080p/4K brightness, colour and contrast patterns; the
  image path measures within ±2 levels of the source.
- Pending: a deliberate live-stall test of the rebuffer watchdog, exact
  linear BT.601→BT.709 primaries conversion, memory pressure (`flex`)
  under the 395-channel workload, 4K/HDR and full add-on coverage. The
  release series does not include these changes yet; this alpha is built
  from the development series.

## 0.1.1ea (2026-11-25)

El directo usa el reloj de audio como maestro en vez del resample de
ActiveAE. **Construido, empaquetado, subido y validado en consola para
sincronización A/V.** Pendiente: ejercitar el watchdog de rebuffer con
un stall real.

- El log de TVN3 en `dy` mostró 46 errores A/V entre -1001 y +1586 ms,
  oscilando con un ciclo de ~30–50 s y saltos cada ~4,4 s. No era el
  ancla de arranque ni el rebuffer: era el lazo PI de resample.
- En PS4, un stream realtime ya no se fuerza a `SYNC_RESAMPLE`.
  `CVideoPlayerAudio` queda en `SYNC_DISCON` (clock feedback): el audio
  no cambia de velocidad; el reloj de vídeo se ajusta al audio con
  `CDVDClock::ErrorAdjust`.
- Se mantiene el watchdog de rebuffer de `dz`.
- El patrón local ya usaba clock feedback y no mostraba la oscilación.

**Artefacto:** `dist/kodi-ps4-0.1.1ea.pkg` (686.948.352 B), SHA-256
`0a86abfee388c122d8c98060da9dade0323f951b46b5248d42432e37e71b7cb0`.

Detalle: `docs/sessions/2026-11-25-rea-stack-hls.md` §35.

## 0.1.1dz (2026-11-25)

El directo recupera el sincronismo A/V después de un rebuffer. **Construido,
empaquetado y subido; pendiente de validar en consola.**

- `dy` ya corrigió el arranque (ancla con el cache real; error inicial
  +23,6 ms / -3,0 ms, no +941,9 ms).
- Quedaba el stall: el reloj seguía corriendo mientras el vídeo estaba sin
  datos; al volver el segmento HLS, el vídeo entraba ~8 s tarde y el audio
  ~12 s detrás, y ActiveAE ignoraba el error.
- `dz` añade un watchdog: si el PTS en pantalla va >2 s detrás del reloj,
  `FlushBuffers()` + nuevo sync inicial (ancla de `dy`). Cooldown de 30 s
  para no entrar en bucle.
- No se toca shader, FBO, present, audio sink ni triple buffer.

**Artefacto:** `dist/kodi-ps4-0.1.1dz.pkg` (686.948.352 B), SHA-256
`36632809c219eb08eecdb94fba3e86850e6aa466f999a77c4b92db72aa1352d7`.

Detalle: `docs/sessions/2026-11-25-rea-stack-hls.md` §32.

## 0.1.1dy (2026-11-25)

El audio deja de adelantarse en los canales en directo. **Construido,
empaquetado; pendiente de validar en consola.**

- El vídeo ya usa triple buffer (`FRAME_BUFFERS 3`) y presenta a 59,9
  fps; el desfase no era de vsync.
- En un stream en directo, Kodi anclaba el reloj con
  `starttime - cachetotal - 400 ms` (850 ms + 400 ms en TVN3), aunque el
  sink ya estaba reproduciendo con solo 330 ms en vuelo. El reloj
  quedaba 949 ms por detrás del audio: error inicial de ActiveAE
  +941,9 ms y ciclo de resample audio rápido/lento.
- PS4 ancla con el retardo real (`starttime - cachetime`), como el
  camino no-realtime. El reloj de TVN3 pasa de -949589 us a -30139 us.
- No se toca el shader, el FBO/viewport ni el pipeline de present.

**Artefacto:** `dist/kodi-ps4-0.1.1dy.pkg` (686.948.352 B), SHA-256
`867e895d49c7b7f3e00a7e28df7055ef2281badd8b0b4b68df8f85147d8406c9`.

Detalle: `docs/sessions/2026-11-25-rea-stack-hls.md` §28.

## 0.1.1dx (2026-11-25)

La imagen BT.601 usa el **mismo shader base y la misma matriz YUV de
origen** que los canales que se ven; sin programa colconv y sin pliegue
de primarias. **Construido, empaquetado y subiendo; pendiente de
validar.**

- `0.1.1dw` se descartó antes de instalar: el pliegue manual de
  primarias podía alterar la imagen. `dx` es el paso mínimo de imagen:
  `BaseYUV2RGBGLSLShader` no añade `XBMC_COL_CONVERSION` y usa
  `GetYuvMat()` tal cual.
- El shader base (`PS4 packed YUV`, 39 uniforms) es el mismo que
  reproduce el BT.709 y los canales que se ven. El BT.601 conserva su
  matriz YUV de origen; la conversión de primarias exacta queda como
  seguimiento.
- FBO 896x480, viewport 896 y recorte 854/896 se mantienen.

**Validado en consola:** TVN3 muestra imagen con el shader base; el
camino BT.601/TVN3 ya se comporta como los canales BT.709. El color
queda en primarias de origen (BT.601) hasta reintroducir la conversión
exacta en el `m_yuvmat` con el orden correcto.

**Artefacto:** `dist/kodi-ps4-0.1.1dx.pkg` (686.948.352 B), SHA-256
`a50a10c7c2f817b788c586f8cd83f03a376c945f2c3f104cc3a274dc00edd795`.
Detalle: `docs/sessions/2026-11-25-rea-stack-hls.md` §27.

## 0.1.1dw (2026-11-25)

La imagen BT.601 pasa al **shader base** que usan los canales que sí se
ven. **Construido, empaquetado y subiendo; pendiente de validar.**

- El frame inicial del MKV BT.601 tiene **45.998 píxeles negros puros**;
  el programa `XBMC_COL_CONVERSION` de 43 uniforms cae, mientras el
  base de 39 (BT.709) reproduce. No es un problema de tonalidad: es el
  camino de imagen.
- `BaseYUV2RGBGLSLShader` ya no añade `#define XBMC_COL_CONVERSION`.
  La matriz de primarias se pliega a mano en el `m_yuvmat` 4x4
  (`primMat[i][k] * yuvMat[k][j]`), sin usar los operadores template
  que no están instanciados en PS4.
- El pase final y el recorte 854/896 no cambian. La conversión lineal
  exacta (gamma/pow) queda como seguimiento; esta iteración prioriza
  que la imagen se comporte como los otros canales.

**Artefacto:** `dist/kodi-ps4-0.1.1dw.pkg` (686.948.352 B), SHA-256
`35a0170c19d2032532203158a29f9fae8a31671a8707adab4ca95f01b9527a8a`.
Detalle: `docs/sessions/2026-11-25-rea-stack-hls.md` §27.

## 0.1.1dv (2026-11-25)

Segundo ajuste del shader BT.601→BT.709. **Construido, empaquetado y
subiendo; pendiente de validar TVN3.**

- `du` (tres `dot()`) siguió cayendo en el primer draw final: negro,
  spinner, CE-34878, sin entrada nueva en `crash.log` ni `guard-fail`.
  El shim sigue mostrando `unis=43`, FBO 896x480 y
  `vp=0,0,896,480`, pero muere antes del `present`.
- `dv` cambia los `pow(vec3, vec3(m_gammaSrc))` y
  `pow(vec3, vec3(m_gammaDstInv))` por **tres `pow` escalares** y
  compila solo las variantes `XBMC_COL_CONVERSION` con `psbc -Od`
  (workaround del optimizador). El shader base y el resto siguen
  optimizados.
- La variante progresiva `PS4_PACKED_colconv` pasa a **`f99a1be7`**.
  En el shim debe verse un `pblob` distinto de 8750; si sigue en 8750,
  el runtime no cargó el blob nuevo.

**Artefacto:** `dist/kodi-ps4-0.1.1dv.pkg` (686.948.352 B), SHA-256
`b46b4c4485f1477b92058ab47864167f1cbb9ba2d5f82b85ced0e5cb41e4738b`.
Detalle: `docs/sessions/2026-11-25-rea-stack-hls.md` §26.

## 0.1.1du (2026-11-25)

Aísla y ataca el shader de conversión **BT.601→BT.709**. **Construido,
empaquetado y subiendo; pendiente de validar TVN3.**

- A/B con `dt`: `calib_854x480_bt709.mp4` (BT.709, sin conversión)
  reproduce con el mismo FBO 896x480 y `vp=0,0,896,480`; TVN3
  (SMPTE_170M) cae en el primer draw final. El 854 y el decoder ya están
  bien; el problema es la variante de shader con
  `XBMC_COL_CONVERSION`.
- La variante usa `m_primMat` (mat3) + `m_gammaSrc`/`m_gammaDstInv`.
  `du` sustituye `m_primMat * rgb.rgb` por tres `dot()` explícitos en
  `gles_yuv2rgb_basic.frag`, `gles_yuv2rgb_bob.frag` y
  `gles310_yuv2rgb_filter.frag`, semánticamente idénticos.
- Se regeneraron los 353 blobs de vídeo; el hash de la variante
  progresiva `PS4_PACKED_colconv` pasa de `5b2c5781` a `ebca27b5`.
  El shim debe registrar `unis=43`, `ps=256` y cargar `ebca27b5.bin`.
- Incluye `dt` (viewport 896 + decoder align64).

**Artefacto:** `dist/kodi-ps4-0.1.1du.pkg` (663.879.680 B), SHA-256
`19fa6ae4f9bd5fa76aed2b1ace5a0932bc56288cbfdde7af5f61241b08bc7765`.
Detalle: `docs/sessions/2026-11-25-rea-stack-hls.md` §25.

## 0.1.1dt (2026-11-25)

Alinea el **viewport del pack** al ancho de textura (896) en vez del
ancho visible (854). **Construido, empaquetado y subiendo; pendiente de
validar TVN3.**

- El `glshim-shim.log` muestra que 1280/1920 usan un viewport igual al
  FBO (`0,0,1280,720` / `0,0,1920,1080`), pero 854x480 crea un FBO de
  **896x480** y dibuja el pack con `0,0,854,480`. Es el único estado GPU
  que sigue en 854; hardware y software comparten ese pase y ambos caen.
- `PackVideoToRGBA` pasa a `glViewport(0,0,textureWidth,H)`, proyección
  y quad de `textureWidth`, UV 0..1 (la textura de origen también está
  padded); el pase final sigue recortando `m_sourceWidth/m_packedWidth`
  (854/896). Para 1280/1920 es no-op.
- Incluye el `maxFrameWidth = align64(W)` de `ds` (854→896), que alinea
  la copia de frame nativa de 4 planos.
- `video-trace` activo para la prueba.

**Artefacto:** `dist/kodi-ps4-0.1.1dt.pkg` (640.679.936 B), SHA-256
`591ff363ace72c8575df42f8b5d9ae19a2fe503968d94a738de5fc1e0b4b00f7`.
Detalle: `docs/sessions/2026-11-25-rea-stack-hls.md` §23–24.

## 0.1.1ds (2026-11-25)

Alinea el ancho del decoder nativo a **64 px** (bloque horizontal de la
copia de frame de 4 planos), no a 16. **Construido, empaquetado y
subiendo; pendiente de validar TVN3.**

- `0.1.1dr` (854→864) seguía cayendo en CE-34878. El `glshim-shim.log`
  muestra que el primer frame crea el FBO 896x480, dibuja el pack y
  muere en el draw final YUV2RGB, sin `present`.
- REA de `libSceVdecCore.sprx`: `FUN_000602c0` cuenta la altura en
  macrobloques de 16 (`ushort[+0x38] * 16`); `FUN_00046250` copia 4
  planos con `SceVdecShaderFrameCopyY/C` y consume el ancho en bloques
  de 64 px (4 MB). Con 864 (13,5 bloques) el último bloque queda a
  medias y lee fuera de la superficie origen.
- El port pasa a `maxFrameWidth = (w + 63) & ~63` (854→896); la altura
  sigue en 16. El objeto recompilado contiene `paddd` (63/15) + `pand`
  (~63/~15); se reemplazó en el `libavcodec.a` externo (backup
  `libavcodec.a.bak-20261125-align64`).
- Incluye el renderer de `dq`/`dr` (pitch 64, FBO recortado) y el fix de
  build externo. `video-trace` queda activo para la prueba.

**Artefacto:** `dist/kodi-ps4-0.1.1ds.pkg` (640.679.936 B), SHA-256
`e26eb55341bda3a48d54360d8d092d51c3caef86f43c8ec9e198865a26dd00dd`.
Detalle: `docs/sessions/2026-11-25-rea-stack-hls.md` §23.

## 0.1.1dr (2026-11-25)

Traduce el ancho macrobloque al decoder nativo de PS4. **Construido,
empaquetado y subiendo; pendiente de validar TVN3.**

- REA/Ghidra sobre `libSceVdecCore.sprx`
  (`609bb841…7d57`): `FUN_00046250` copia el frame con **4 planos** y
  los shaders `SceVdecShaderFrameCopyY/C` + `SceVdecShaderCopyPackY/C`;
  `FUN_0000df20` valida geometría y `frameBufferSize`.
- El port configuraba `maxFrameWidth = w` sin alinear; TVN3 es 854,
  mientras la altura ya se alineaba a 16. Se traduce a
  `maxFrameWidth = (w + 15) & ~15` (854 → 864). El objeto recompilado
  contiene `paddd/pand` y se reemplazó en el `libavcodec.a` externo
  (backup `libavcodec.a.bak-20261125-width`).
- Incluye el renderer `dq` (pitch 64) y el fix de build externo.

**Artefacto:** `dist/kodi-ps4-0.1.1dr.pkg` (640.679.936 B), SHA-256
`7ac68bc27eda678a4f15e76ce3085fba9e8064b31b50af572f9b14ce66ac9668`.
Detalle: `docs/sessions/2026-11-25-rea-stack-hls.md` §22.

## 0.1.1dq (2026-11-25)

Alinea el renderer a las resoluciones reales de los canales.
**Construido, empaquetado y subiendo; pendiente de validar TVN3.**

- Sondeo de 369 entradas: 156 variantes 1280x720, 127 1920x1080,
  **48 854x480**, 32 426x240, 18 640x360 y varias 850/852/856x480,
  720x544, etc. 100 sin `RESOLUTION` y 11 fallidas.
- El renderer usaba `m_sourceWidth=854` para el FBO y las coordenadas
  finales, mientras GNM redondea el pitch a 896. Eso mezcla padding y
  puede fallar en el primer frame de TVN3 (CE-34878).
- `m_textureWidth = align64(W)` para texturas NV12/FBO; el pack shader
  muestrea `W/textureWidth` y el shader final recorta el FBO al mismo
  rectángulo. 1280/1920 no cambian; 854/850/852/856/426/720 se alinean.
- TVN3 usa 854x480 (48 variantes de la lista) y es el primer caso de
  prueba. Si sigue fallando, el A/B es desactivar `videodec2`.

**Artefacto:** `dist/kodi-ps4-0.1.1dq.pkg` (640.679.936 B), SHA-256
`1d5c8d418296d3026c6583a4a706a27ddf82811307920e092bf76eb013f47d21`.
Detalle: `docs/CHANNEL-RESOLUTIONS.md` y
`docs/sessions/2026-11-25-rea-stack-hls.md` §21.

## 0.1.1dp (2026-11-25)

Recupera **Videodec2 y HTTP nativo** en el paquete de calibración.
**Construido, empaquetado y subido; pendiente de instalar y validar.**

- El run de `do` (13:36–13:38) cargaba el canal pero no mostraba vídeo:
  `Videodec2 requested but not built` y HLS por OpenSSL
  (`[tls] IO error: End of file`) en `media_1000/2500/4500.m3u8`.
  Las barras locales se veían porque usan software y no red.
- **Causa:** `dn`/`do` se enlazaron en `$HOME/kodi-build-ps4`
  (FFmpeg **interno**, sin `h264_videodec2` ni `ps4http`). El árbol
  correcto es `build/kodi-ps4-openssl`
  (`ENABLE_INTERNAL_FFMPEG=OFF`, `DEPS_PS4=$HOME/kodi-deps-ps4-openssl`),
  que usa `$HOME/kodi-deps-ps4-openssl3/ffmpeg`.
- `dp` reconstruye el binario en ese árbol con los guards de shader y la
  EOTF sRGB exacta; el binario contiene `PS4HTTP open` y
  `h264_videodec2`.

**Artefacto:** `dist/kodi-ps4-0.1.1dp.pkg` (640.679.936 B), SHA-256
`8af0656562e2e217dc1c8115d2bae26412f64db1134f36423e525d86a2b4bf59`.
Detalle: `docs/sessions/2026-11-25-rea-stack-hls.md` §20.

## 0.1.1do (2026-11-25)

Cierra el residuo de sombras de la calibración. **Construido,
empaquetado y subido.** ⛔ **No usar para PVR/HLS:** se enlazó con el
FFmpeg interno y no lleva Videodec2 ni `ps4http`; solo es válido para
el vídeo local de calibración. Usar `0.1.1dp`.

- Captura de barras del 13:25 (`build/screenshots/2026-11-25-dn-bars-bt709.jpg`):
  las barras 75 % quedan dentro de ±5 de la fuente y el gris lateral es
  neutro (±3). El degradado coincide en ±2 desde 66 hasta 255, pero en
  sombras la captura queda por debajo: 18→10, 43→39.
- Causa: `PS4_SRGB_SWAPCHAIN` usaba `pow(2.2)`, que no tiene el tramo
  lineal de sRGB y comprime el near-black. `do` usa la EOTF sRGB exacta
  (`c/12.92` / `((c+0.055)/1.055)^2.4`).
- Los 353 blobs de vídeo se regeneraron; `check-shader-bins.py` pasa.
- `crash.log` de la captura sigue en 11.426 B, sin entrada nueva;
  `thread.log` 0 `guard-fail`; `flex` 130 MB; renderer 1920x1080@60
  `fmt=0 shader=16`.

**Artefacto:** `dist/kodi-ps4-0.1.1do.pkg` (640.679.936 B), SHA-256
`3a67184b31316848ba851896e77fb99a8b35da4d40c356eee5c3294ccaa02ad8`.
Detalle: `docs/sessions/2026-11-25-rea-stack-hls.md` §19.

## 0.1.1dn (2026-11-25)

Corrige el **crash del canal SD BT.601** y completa la calibración de
color. **Construido, empaquetado y subido; pendiente de instalar y
validar en consola.**

- **Crash 12:40:** un canal 854x480/30 SMPTE 170M pidió el shader
  `PS4_PACKED + XBMC_COL_CONVERSION`; el blob no existía. El vertex
  también cambiaba de hash aunque su código no usa el define. Kodi
  reintentó cada frame (109 `missing 4bb41007`), agotó los 128 programas
  del shim (`glCreateProgram` → 0) y terminó en SIGSEGV
  (`crash.log` +362 B, `rip=0x20df3f690`). No fue red, buffer ni pila:
  `flex` 122 MB, 0 `guard-fail`, 242 opens/443 cierres nativos.
- **Shaders:** `gen-video-shader-bins.py` genera las 352 combinaciones
  de fragment (11 formatos × color-conversión × tonemap × dither) y un
  único `yuv2rgb_vert.bin` estable. `PS4ShaderBin` usa el hash exacto
  para las variantes y los nombres estables solo para la base ES 1.00.
- **Resiliencia:** `m_shaderFailure`/`m_packShaderFailure` cortan el
  reintento por frame; un fallo de shader deja el error del reproductor
  en vez de una tormenta de programas. El A/B de variantes vuelve a 0
  tras un enlace exitoso.
- **Color:** el canal SD usa la matriz BT.601→BT.709 D65; el HD BT.709
  queda sin conversión de primarias. Sin saturación ni tinte
  artificiales. El patrón de barras estaba etiquetado `bt470bg`; se
  subió `/data/videos/calibracion/calib_01_bars_bt709.mp4` con VUI
  BT.709 correcta.
- **Build:** se usa `BUILD_DIR=$HOME/kodi-build-ps4`;
  `build-kodi-ps4.sh` añade el SWIG de `setup-swig.sh` al `PATH`
  (`FindSWIG` usa `NO_CACHE` y fallaba al reconfigurar).

**Artefacto:** `dist/kodi-ps4-0.1.1dn.pkg` (617.545.728 B), SHA-256
`e23f4c3874450935f00b748a19a1871e9d066cd33a826cc0711b6bc3499bd69e`.
Detalle: `docs/sessions/2026-11-25-rea-stack-hls.md` §18.

## 0.1.1dm (2026-11-25)

Desactiva el keepalive HLS con el protocolo nativo. **Construido y
empaquetado; pendiente de instalar y validar en consola.**

- El run `dl` reprodujo ~11 s de vídeo a 1920x1080/30 fps; el guard
  buffer no detectó ninguna lectura fuera de tamaño. El crash llegaba
  tras el keepalive HLS.
- **Causa raíz (REA):** `ff_http_do_new_request2` hace
  `priv_data` → `HTTPContext*` y escribe en `+0x2060`/`+0x276c`. El
  protocolo nativo se llama `"https"` pero su `priv_data_size` es 0x80
  (`PS4HttpContext`), así que el keepalive corrompe heap/pila.
- `CDVDDemuxFFmpeg` fuerza `http_persistent=0` cuando existe
  `native-https`/`native-http`; el fichero `http-persistent` no puede
  reactivarlo con nativo. El HLS sigue usando `ps4http` para cada
  segmento (carga rápida) sin el keepalive.
- Evidencia: `build/rea-20261125/http-keepalive-typeconfusion.txt`.

**Run `dm` (12:28-12:36):** varios canales HD y paradas con O, **sin
crash nuevo**; `flex` estable en 104 MB, `thread.log` sin guards
corruptos, `http-native.log` con todas las peticiones cerradas y sin
`GUARD-OVERRUN`. La parada devuelve a Home porque el canal se abrió
desde Home (`Home.xml` activo antes de `OpenFile`), no desde
`MyPVRChannels.xml`; es la pila de ventanas estándar de Kodi, no un
fallo de buffer/red. **Un run posterior (12:39–12:40)** abrió un canal
SD 854x480 SMPTE 170M y terminó en crash: faltaba el shader
`PS4_PACKED + COL_CONVERSION` (ver `0.1.1dn`).

**Artefacto:** `dist/kodi-ps4-0.1.1dm.pkg` (595.722.240 B), SHA-256
`612b3d8b1c89e4a53ff72cc495682789bf13333490c4d76e5c446d84c69943b7`.
Detalle: `docs/sessions/2026-11-25-rea-stack-hls.md` §16-17.

## 0.1.1dl (2026-11-25)

Corrección del **delete de handle 0** y guard buffer de lectura.
**Construido y empaquetado; pendiente de instalar y validar en consola.**

- Los logs de `dk` mostraban `open reuse old req=0 conn=0`: el chequeo
  de reuso se basaba en `req/conn >= 0`, y un `priv_data` recién
  cero-inicializado tiene `req=conn=0`. Cada primer open llamaba a
  `sceHttpDeleteRequest(0)`/`sceHttpDeleteConnection(0)`, corrompiendo
  el estado nativo antes de la rotación de segmento.
- `dl` usa un flag `seen_open` (solo limpia un contexto ya abierto) y
  `ps4http_close_request` solo borra handles `> 0`.
- **Guard buffer**: `ps4http_read` lee en un buffer propio con una
  redzone de 64 B (`0xA5`) y copia a FFmpeg solo tras validar `n <= size`
  y la redzone; si la librería nativa escribe fuera, deja
  `read GUARD-OVERRUN` y `EIO`.
- Se mantiene el cierre del request nativo en el primer EOF, el cache
  de EOF y los 2 MiB de stack.

REA del objeto final (SHA-256 `367c686a…0154d`): `ps4http_open2`
`CMP [RBX+0x68],0` (seen_open) y `ps4http_read` `CMP byte [R12+i],0xa5`
(guard); evidencias en `build/rea-20261125/ps4http-dl-rea.txt`.

**Artefacto:** `dist/kodi-ps4-0.1.1dl.pkg` (595.722.240 B), SHA-256
`952ef4a2ea22242411585b078a67532509f5b67d171cacdfe6170527504bdf6e`.
Detalle: `docs/sessions/2026-11-25-rea-stack-hls.md` §14.

## 0.1.1dk (2026-11-25)

Vuelta a la librería nativa y endurecimiento del traductor `ps4http`.
**Construido y empaquetado; pendiente de instalar y validar en consola.**

- El A/B sin `native-https` (Curl/OpenSSL) da **pantalla negra**: el WAF
  de mdstrm no acepta OpenSSL. Se restauró `native-https` y
  `hls-multiple=1`; con nativo el canal **carga ultra rápido** y el
  primer frame se imprime.
- El crash de rotación de segmento persiste con prefetch on/off; no es
  memoria, pila ni decoder. El contexto `ps4http` del segmento anterior
  queda en `read eof` sin `close`.
- `dk` adapta el traductor a la librería nativa:
  - `ps4http_read` cachea EOF y **cierra el request/connection nativo**
    en el primer `n==0`; las lecturas posteriores devuelven EOF sin
    volver a llamar a `sceHttpReadData` (el log mostraba dos EOF
    seguidos).
  - `ps4http_open2` limpia handles/strings de un `URLContext` reusado
    antes de sobrescribirlos (`open reuse`).
  - Se mantiene el guard `n <= size`, los clamps y los 2 MiB.

**Artefacto:** `dist/kodi-ps4-0.1.1dk.pkg` (595.722.240 B), SHA-256
`9381c7c6faf94679afe4d6b2095e41083e3466b29a778f7f3937d3218c6f7093`.
Detalle: `docs/sessions/2026-11-25-rea-stack-hls.md` §13.

## 0.1.1dj (2026-11-25)

Segunda iteración del crash de memoria. **Construido y empaquetado;
pendiente de instalar y validar en consola. No publicar.**

**Crash de `di` (11:32):**
- Stack de 2 MiB real, `custom=0`, ~9,5 KiB usados: no es agotamiento.
- `regs_off=0 detected=0`: la heurística de offset del `ucontext` **no
  encontró** un RSP alineado; el RSP real es `0x…daa6` (2 mod 8) y el
  desplazamiento de `uc-stack` es consecuencia del propio RSP
  corrompido, no de la lectura. Se retira la heurística.
- `flex` vuelve a 0 KB; `kodi.log` repite
  `Could not allocate 1048608 bytes. Out of memory.`
  (`ReallocTexture`/`CacheCharacter`). El crash es del hilo
  `VideoPlayer`, después del `HLS request`, con el HTTP nativo ya en
  `read eof`. El PVR no está en el frame.
- **Bug encontrado:** `PS4MemoryReleaseForPlayback()` retornaba si
  `flex == 0` (justo cuando hace falta) y `Application::OpenFile` solo lo
  llamaba para `VIDEO::IsVideo(item)`, no para items `pvr://`. Por eso
  no aparece `playback-release-before` en los logs y la GUI llega al
  crash con `flex=0`.

**Cambios de `dj`:**
- `PS4MemoryReleaseForPlayback`: se elimina el early return por
  `flex==0`; se llama también para `item.IsPVR()`.
- Se retira el detector de offset del `ucontext`; el handler registra
  `rsp_mod8`/`rbp_mod8` y conserva el RSP real.
- Se mantienen 2 MiB de stack, los clamps y el canario.

**Run de `dj` (11:44):** el fix funciona: `playback-release-before/after`
con `flex=155 MB`, sin OOM; `videodec2` crea, entrega el primer AU
(82.919 B), `out fmt=0x0 1280x720` y el renderer configura 1280x720 a
30 fps. **El primer frame se imprime.** El crash persiste en la
rotación de segmento HLS: tras el `read eof` y el `HLS request` de
`…4910308.ts`, antes del `ps4http_open2`; `rsp_mod8=6`, `rbp=0xFE…`.
No es memoria, pila ni decoder. Con `/data/kodi-ps4/hls-multiple=0`
(`multiple=off`) el crash persiste en el mismo punto: el prefetch HLS no
es la causa. Se renombró `native-https` a `native-https.off` para el
siguiente A/B con Curl/OpenSSL.

**Artefacto:** `dist/kodi-ps4-0.1.1dj.pkg` (595.722.240 B), SHA-256
`7e4bc9624770c481212c605fc575ec42455a02033741c349953966a4fedb81a7`.
Detalle: `docs/sessions/2026-11-25-rea-stack-hls.md` §9-11.

## 0.1.1di (2026-11-25)

A/B de memoria y corrección del contexto de crash. **Construido y
empaquetado; pendiente de instalar y validar en consola. No publicar.**

**Crash de `dg` (11:16):**
- Hilo `36523302464`, SIGBUS-PS4, stack real de 4 MiB
  (`0x7e676c000..0x7e6b6c000`), `custom=0`, `rsp` dentro del stack y
  solo ~20 KiB usado: **no es agotamiento de pila**.
- `http-native.log`: todos los segmentos con `status=200`, lecturas
  completas y `read eof`; el último es `…4910096.ts` (1.569.236 B). El
  crash ocurre tras el `HLS request` de `…4910098.ts`, **antes** del
  `PS4HTTPNATIVE open enter`: no está dentro de `libSceHttp`/`libSceSsl`.
- El PVR `pvr.iptvsimple 22.6.5` solo aporta la URL
  (`GetChannelStreamProperties` → `VideoPlayer::OpenFile(pvr://…)`); el
  parche local limita M3U/EPG a 64 MiB y no corre en el hilo HLS.
- `PS4MEM`: `flex` cae `38 → 23 → 12 → 0 MB`; `h264_videodec2` falla
  dos veces con `CreateDecoder 0x811d0100` (fallback software). Hay 34
  hilos × 4 MiB = 136 MB de stacks; el `flex=0` es el sospechoso
  directo.
- El `uc-stack` de `dg` sale desplazado 2 bytes: el RSP real es
  `rsp_logged + 2` (alineado a 8). `dh`/`di` detectan el offset por
  alineación + mapping antes de leer `rip/rsp/rbp/rax/cr2`.

**Cambios de `di`:**
- Vuelve al mínimo de **2 MiB** por hilo (ahorra ~68 MB con 34 hilos).
- Detector de offset del `ucontext` y volcado `uc-stack` con el RSP real.
- `PS4MemCanary`/`PS4AllocTrace` y `ThreadCanaryLog` recortan
  `snprintf`/`vsnprintf` antes de `write()`.
- El frame walk exige `rbp`/`next` dentro del mapping del stack.
- En consola se desactiva `mem-map` (tabla BSS) y se mantienen
  `thread-canary`/`mem-canary` para medir el paging.

**Artefacto:** `dist/kodi-ps4-0.1.1di.pkg` (595.722.240 B), SHA-256
`77e41df798a4768b3460287ef9721a2cf18270722f7b7709900ef09e7a03af9e`.
Detalle: `docs/sessions/2026-11-25-rea-stack-hls.md` §8.

## 0.1.1dg (2026-11-25)

Build de diagnóstico del crash de pila del hilo HLS. **Construido y
empaquetado; pendiente de instalar y validar en consola. No publicar.**

**Hallazgos:**
- `de` sí lleva el mínimo de 4 MiB (`__wrap_pthread_create` en
  `0x17589c`, `movl $0x400000`), pero el `thread.log` del round de las
  23:05 había quedado en el 20-11: faltaba `thread-canary` y no se
  registró ningún stack de 4 MiB.
- REA sobre `libSceHttp.sprx`: `sceHttpReadData` (0x12100) llama a
  `FUN_00020860` y `sceHttpSendRequest` (0x11ff0) a `FUN_0001efa0`; los
  exports exigen ~16 KiB de stack (`0x3fd0`) y los frames son pequeños.
  El fallo no es un agotamiento simple en la frontera de la API.

**Cambios:**
- Canario de hilos auto-activable si existe `thread.log`; registra
  `stack`, `attr` y `custom` (stack proporcionado por el llamador).
- Tabla de stacks por hilo (sin locks) y `crash.log` con
  `stack=start..end`, `uc-stack[i]` desde `rsp` y rango de imagen
  derivado de `&PS4CrashWrite` (fself en `0x200000000`).
- `ps4http`: traza `PS4HTTPNATIVE thread=…` de `open/send/read/seek/
  close`, contador de lecturas/bytes, validación `n <= size` con
  `read OVERRUN` y liberación del contexto si `url_open2` falla.

**Auditoría de overflows (pila/punteros/registros/paginación):**
- `ThreadCanaryLog` y `PS4CrashWrite` recortan el resultado de
  `vsnprintf`/`snprintf` a `sizeof(line)-1` antes de `write()`; antes un
  mensaje largo podía leer fuera del buffer de pila.
- La tabla de stacks invalida el slot antes de actualizar `start`/`end`
  (un `pthread_t` reciclado no se empareja con bounds viejos).
- El recorrido de frames valida `rbp` y `next` dentro del mapping
  registrado (`stackStart..stackEnd`); antes un `rbp` salvaje dentro de
  la ventana de 8 MiB podía tocar una página no mapeada.
- `uc-stack` limita a 24 palabras y a `(stackEnd-rsp)/8`, con 64 KiB de
  margen sobre el guard page.
- `PS4MemCanary` (`PS4PAGE`/`PS4MEM`) y `PS4AllocTrace::StartMap`
  recortan el resultado de `snprintf` antes de `write()`; eran los otros
  dos puntos con el mismo patrón.
- REA del objeto final (`f8c4bc86…43be`): clamp `CMP RAX,0x13f` en
  `ThreadCanaryLog`, `AND -0x10000000`/`+0x8000000` y
  `CMP [RBP-0x50]/[RBP-0x48]` en el handler; evidencia en
  `build/rea-20261125/overflow-audit.txt`.

**Artefacto:** `dist/kodi-ps4-0.1.1dg.pkg` (595.722.240 B), SHA-256
`347ca8128e549776c1fea8b2835ee393ef91d95d68fc6ecfd91a7c067fb58a9e`.
Sustituye a `df` (mismos cambios más la auditoría de overflows).
Detalle y matriz pendiente:
`docs/sessions/2026-11-25-rea-stack-hls.md`.

## 0.1.1de (2026-11-24)

Transporte HTTP(S) nativo `libSceHttp`/`libSceSsl` para FFmpeg, con
TVN 24 Horas reproduciendo por segmentos TS 200 y audio. Sustituye la
vía OpenSSL/mbedTLS en el media de mdstrm (el WAF resetea ambos).
**Subido. La sesión de 23:05 reprodujo TVN 24 pero volvió a crashear dos
hilos (`rbp=0xFE…`, `rip` en pila); el stack de 4 MiB no basta. No
validado; plan 2026-11-25.**

**Cambios:**
- `libavformat/ps4http.c` + parche `019`: protocolo `http`/`https`
  nativo, template SSL global, user-agent PlayStation, cabeceras,
  cookies, redirects y Range/seek. Toggle
  `/data/kodi-ps4/native-http`/`native-https`; fallback OpenSSL.
- Pools nativos: net 1 MiB, SSL 512 KiB, HTTP 512 KiB (el SDK usa
  128 KiB); corrige `SCE_SSL_ERROR_OUT_OF_MEMORY` (`0x809517D5`).
- Curl/FFmpeg conservan `X25519:P-256`; el dispatch ADX/BMI2 de
  OpenSSL se neutraliza en el empaquetado (8 sitios,
  `scripts/patch-openssl-noadx.py`) porque el Jaguar no ejecuta
  `mulx/adcx/adox`.
- Stack mínimo de hilo: 4 MiB (antes 2); `dd` desbordó el hilo HLS.
- Guard de imágenes: solo difiere >512×512; los iconos de canal cargan
  con vídeo activo.

**Artefactos:** `db` (0953f304…), `dd` (413fedc1…), `de`
(`dist/kodi-ps4-0.1.1de.pkg`, `e8d33c6f…e8f53`, subido). Detalle:
`docs/PS4-NATIVE-HTTP.md` y
`docs/sessions/2026-11-24-medicion-conexiones.md`.

## 0.1.1cu (2026-11-24)

Build de diagnóstico para el TTFB de ~5 s en conexiones HLS reutilizadas
(no es el handshake ni WiFi: también aparece en Ethernet y con
OpenSSL/Curl; ver `docs/sessions/2026-11-24-medicion-conexiones.md`).
**Pendiente de validar en consola.**

**Diagnóstico:**
- FFmpeg `011`: `TCP_QUICKACK` se re-arma antes/después de cada `recv`
  (era one-shot), se registra si Orbis lo soporta y se añaden los knobs
  `/data/kodi-ps4/tcp-quickack` (0/1) y `/data/kodi-ps4/tcp-keepidle`
  (1–60 s).
- FFmpeg `018`: trazas `PS4TLS: handshake-start/end` y de cada
  `send/recv` durante el handshake, con versión y cifrado.
- Kodi: log `PS4TCP: curl quickack rc=...`; knob
  `/data/kodi-ps4/http-persistent` (0/1); el error de sincronía de audio
  grande se registra 1 vez/s (antes ~40k líneas).
- FFmpeg mbedTLS reconstruido con `__ORBIS__`/Videodec2 y la serie
  `001,002,008,009,010,011,014,016,017,018`.

**Artefacto:** `dist/kodi-ps4-0.1.1cu.pkg` (subido a consola).

## 0.1.1ct (2026-11-24)

Ajuste del buffer para WiFi 2,4 GHz donde el kernel Orbis no permite reducir
el RTO.

**Fix:**
- Cola del player 10 s → **20 s** en PS4 (`/data/kodi-ps4/queue-time-sec`,
  4..60): con segmentos de 5 s el demuxer lee 4 segmentos por delante y
  oculta el handshake TLS de ~5 s (RTO del enlace) mientras reproduce.

**Evidencia (log `cs`):** TCP connect 13 ms, TLS resumed handshake 5,38 s;
las opciones thin-stream del parche 011 se ignoran en Orbis
(`setsockopt(TCP_KEEPINTVL): Protocol not available`). El transfer es
rápido (0,15–0,26 s) cuando la conexión se reutiliza; el CDN alterna
`keep-alive`/`close`.

**Artefacto:** `dist/kodi-ps4-0.1.1ct.pkg`.

## 0.1.1cs (2026-11-24)

Optimización del path FFmpeg para WiFi 2.4 GHz (la PS4 no tiene 5 GHz), de
modo que si el enlace lento funciona, cualquier red superior también.

**Fixes:**
- `011-ffmpeg-all-ps4-tcp-tuning.patch`: añadidas al socket de FFmpeg las
  opciones thin-stream que ya tenía curl — `TCP_QUICKACK`,
  `TCP_THIN_LINEAR_TIMEOUTS`, `TCP_THIN_DUPACK` y `TCP_USER_TIMEOUT=15 s`.
  El RTO inicial del enlace (≈5 s) baja y una conexión muerta se reemplaza
  rápido en vez de colgar el fetch del segmento.
- El path FFmpeg lee `/data/kodi-ps4/net-buffer-kb` (antes fijo en 256 KiB;
  la consola usa 1024).
- Verificado: MTU=1500, MSS=1400 (pre-tune 536), `buf_kb=1024`.

**Contexto:** el log mostraba `Opening` → `206 Partial Content` en ~5,3 s
por segmento (RTO de TCP en WiFi), con el CDN alternando
`Connection: keep-alive`/`close`. Con las opciones thin-stream el coste por
segmento debería caer a ~0,2–1 s y la cola de 10 s absorbe el resto.

**Artefacto:** `dist/kodi-ps4-0.1.1cs.pkg`.

## 0.1.1cr (2026-11-24)

Ronda de estabilidad de reproducción en vivo (Ethernet/WiFi) y auditoría de código.

**Fixes:**
- Videodec2 compilado en FFmpeg (`--enable-videodec2`): el decoder hardware no
  estaba enlazado y se usaba H.264 software (~0,73× real).
- Cola del player 4 s → 10 s en PS4 (`/data/kodi-ps4/queue-time-sec`, 4..60):
  el demuxer lee dos segmentos por delante.
- Prefetch HLS (`http_multiple=1`) y `live_start_index=-5`.
- Guard de memoria 160 MB → 96 MB (liberaba los iconos con flex=141 MB).
- Flush de caché DNS negativa en `CURLE_COULDNT_RESOLVE_HOST/PROXY`.
- Log de interfaz de red en el perfil.
- Timers de guard/defer con reloj de pared (`CurrentHostCounter`).
- Deduplicación `NowMs`/`PS4VideoTrace`, constante `MAX_LIVE_SYNC_ERROR_MS`,
  bloques muertos eliminados.
- Parche FFmpeg 018 regenerado (rutas y conteos de hunk correctos).

**Artefacto:** `dist/kodi-ps4-0.1.1cr.pkg`, subido a consola; `cq` retirado.

## 0.1.1cq (2026-11-23)

Release diag que acumula la ronda `co` (propiedad de cadena CA con refcount +
resusión TLS medible) y la ronda `cp` (teardown de Videodec2) más una
revisión completa de los traductores y fixes de freeze/fast-forward en live.

**Fixes de esta ronda:**
- `VideoPlayer.cpp`: buffering por audio deshabilitado para realtime; SpeedAdjust
  deshabilitado; umbral de reanudación 10%→50%; catch-up seek deshabilitado
  para realtime (elimina fast-forward a live edge).
- `DVDDemuxFFmpeg.cpp`: `live_start_index` -1→-6; `max_reload` 1000→5;
  `m3u8_hold_counters` 1000→10; `http_multiple` default 0 (secuencial).
- `CurlFile.cpp`: `IsTransientCurlError` ya no reintenta en timeout (patrón
  V7 Player); thin-stream TCP (`TCP_QUICKACK`, `TCP_THIN_LINEAR_TIMEOUTS`,
  `TCP_THIN_DUPACK`); overflow buffer cap 16 MiB.
- `NetworkFreebsd.cpp`: fix de precedencia en `PingHost`.
- `LinuxRendererGLES.cpp`: `realloc` NULL check + overflow de `planeSize`.
- `tls_mbedtls.c`: refcount `PS4CaEntry` (ronda co).
- `VideoPlayer.cpp`: `UnInit()` después de `StopThread()` (ronda cp).

**Artefacto:** `dist/kodi-ps4-0.1.1cq.pkg` (SHA-256 `2954504d…`), con PVR,
subido a consola. Port capturado y verificado (67 ficheros).

> **Objetivo de producto (2026-11-16).** El port debe dar **soporte
> completo a las extensiones de Kodi** (binarias, Python, repositorios,
> servicios, inputstream/Widevine, PVR, metadata). No vale bloquear
> addons por memoria ni dejar “modo sin addons”. Guía y criterios:
> `docs/ADDONS-SUPPORT.md`.

> **Paquetes vigentes (2026-11-19 23:50).** Instalado/ejecutándose:
> `0.1.1bw` (mbedTLS + Videodec2 + curl multi; red directa validada,
> pero **Videodec2 deja el vídeo local negro** y la guarda de 128 MB
> difiere los iconos con `flex=98 MB`). Para vídeo/GUI estable, volver
> a `kodi-ps4-diag-bv.pkg` = `0.1.1bv` (OpenSSL + H.264 software, red
> validada). En `/data/pkg` quedan solo `bv` y `bw`; `bx` está en
> `dist/` (subida cancelada; **no instalar** hasta verificarlo en una
> sesión con enlace rápido/USB). Se retiraron de la consola
> `kodi-ps4-diag.pkg` (`bu`), `kodi-ps4-diag-bm.pkg` (`bm`),
> `kodi-ps4-diag-bj.pkg` (`bj`) y el parcial
> `kodi-ps4-diag-bx.pkg.partial`. `bt` (software/OpenSSL) y `bs`
> (mbedTLS) quedan en `dist/` como evidencia/backup; `bq`/`br` se
> retiraron de consola y de `dist/`. `bk`/`bl`/`bn`/`bo`/`bp` ya
> estaban retirados.
>
> **Diagnóstico `0.1.1bx` (2026-11-19 23:22).** `kodi-ps4-diag-bx.pkg`
> (596.377.600 B, SHA-256 `6174e72c…`) es el diagnóstico del frame:
> trazas `PS4VIDEO` con `/data/kodi-ps4/video-trace`, `DeleteRenderer`
> → `STATE_UNCONFIGURED` y guard de `Configure`. **Subida cancelada**
> el 2026-11-19 (~23:45); el `bx.pkg` parcial remoto se borró. El
> paquete completo queda en `dist/kodi-ps4-0.1.1bx.pkg`; mañana se
> instala por USB o enlace rápido, no por el FTP 2,4 GHz. No es release.
> Objetivo: localizar si el frame NV12 de Videodec2 se pierde
> antes de `GetPicture` o en el `Configure` del renderer. Plan:
> `docs/PLAN-2026-11-19-VIDEO-FRAME.md`.
>
> **Prueba `0.1.1bv` (2026-11-19 21:27).** `kodi-ps4-diag-bv.pkg`
> (595.656.704 B, SHA-256 `3eb836c4…`) subido a `/data/pkg`, verificado
> por descarga completa e instalado/ejecutándose. **Red validada:**
> `Stat` 10,6 s (un handshake) + `Open` 170 ms (`conns=0`), ≈10 s
> ahorrados; sin coredumps ni `alloc-fail`. `kodi-ps4-diag.pkg` (`bu`)
> sigue como fallback. El proxy LAN está **retirado** (host quemado);
> la consola queda en directo y el workload de 395 canales se
> probará con las URLs directas del M3U. Cadena directa validada:
> master 246 B → variante 511 B → segmento 1.894.100 B en 0,208 s
> (sync MPEG-TS `47 40 00 1a`). Incluye curl multi (DNS + SSL
> session; `Stat`/`Exists` por el multi de la sesión) sobre OpenSSL +
> H.264 software. **Videodec2 no está en este build tree** (`Videodec2
> requested but not built`); `kodi-ps4-diag.pkg` (`bu`, mbedTLS +
> Videodec2) sigue siendo el fallback de vídeo hardware.
>
> **Paquete combinado `0.1.1bw` (2026-11-19 21:46).** `kodi-ps4-diag-bw.pkg`
> (596.312.064 B, SHA-256 `0ccf2130…`) = `bu` (mbedTLS + Videodec2) +
> curl multi. Subido a `/data/pkg` y verificado por descarga completa;
> pendiente de instalar/validar en consola. `bv` sigue instalado y es el
> que validó la red; `bw` es el candidato para vídeo hardware + red.

> **Aviso de subida (2026-11-16, histórico).** La primera subida de `0.1.1aj` falló
> porque la consola quedó offline; al volver se descargó el remoto y se
> verificó que era `0.1.1ah` (`40d76a47…`), no un `aj` parcial. La segunda
> subida de `aj` se verificó descargando el fichero completo
> (`a48f2faa…`). `0.1.1ak` (`75810d95…`), `0.1.1al` (`cfcb6db3…`) y
> `0.1.1am` (`1ba52475…`) se verificaron por descarga completa. La
> primera subida de `am` falló porque la consola se quedó offline; se
> subió de nuevo como `kodi-ps4-diag-new.pkg`, se verificó su SHA y se
> renombró a `kodi-ps4-diag.pkg`. `0.1.1an` (`a4f424ce…`) se subió como
> temporal, se verificó por descarga completa (mismo SHA) y se renombró
> a `kodi-ps4-diag.pkg`. `0.1.1ao` (`f5b39bc3…`) se subió el 2026-11-17
> como `kodi-ps4-diag-new.pkg`, se verificó por descarga completa
> (592.969.728 B, mismo SHA) y se renombró a `kodi-ps4-diag.pkg`.
> `0.1.1ap` (`5e801ac4…`) se subió como `kodi-ps4-diag-new.pkg`, se
> verificó por descarga completa (592.969.728 B, mismo SHA) y se
> renombró a `kodi-ps4-diag.pkg`.
> `0.1.1aq` (`80884d5e…`) se subió como `kodi-ps4-diag-new.pkg`, se
> verificó por descarga completa (592.969.728 B, mismo SHA) y se
> renombró a `kodi-ps4-diag.pkg`.
> `0.1.1ar` (`e9282ecb…`) se subió como `kodi-ps4-diag-new.pkg`, se
> verificó por descarga completa (592.969.728 B, mismo SHA) y se
> renombró a `kodi-ps4-diag.pkg`; es el paquete activo. Prueba en
> consola: `ca-mode shared=1` y TLS iniciado; queda el `alloc-fail` de
> 72 B en PVR.

> **Un solo paquete (2026-11-17, histórico).** La investigación usaba
> **solo** `/user/data/pkg/kodi-ps4-diag.pkg` (`0.1.1ar`, SHA
> `e9282ecb…`). Desde 2026-11-19 se mantiene el activo (`bm`) y un
> fallback OpenSSL (`bj`); ver “Paquetes vigentes”. El resto del bloque
> es historia de la serie `ar`: `0.1.1an`/`ao`/`ap`/`aq` se conservaron
> como evidencia de los coredumps `FGNM00012_1794926168`,
> `FGNM00012_1794928676` y `FGNM00012_1794930702`, pero la limpieza del
> 2026-11-19 dejó solo `bj`/`bl`/`bm` en `dist/`. La serie release sigue
> congelada en `port/` (13 parches, 0 overlay). Política:
> `docs/POLICY-2026-11-16-single-package.md`. Detalle:
> `docs/sessions/2026-11-16-vanilla-separacion.md` y
> `docs/sessions/2026-11-16-plan-correcciones.md`.

## Project notes

- **Vanilla Kodi.** The port only adds translators (GLES/EGL→GNM,
  FFmpeg/network/TLS/DNS, audio) and memory-safety fixes. UI and Kodi logic
  are not modified; any exception is documented in `docs/sessions/`.
- **4→2 bytes.** NV12 chroma is translated to **RG8, 2 B/texel**
  (`GNM_IMG_DATA_FORMAT_8_8`, `0xA20003`, U→G / V→A) since 0.1.1o.
  `PS4_GL_LA_RGBA8` is only the old 4 B fallback. The 0.1.1q–t crash work
  does not change this path.
- **Test console.** Base/slim, **2.4 GHz only**, no Ethernet/5 GHz; the
  host baseline is 5 GHz. Use `CONSOLE=<ip>` for FTP; private addresses are
  not stored in the repository.
- **Packages.** Fake PKG for GoldHEN, title `FGNM00012` from 0.1.1n
  (earlier `FGNM00011`). SHA-256 is the local package hash; remote size is
  checked after upload.
- **Validation rule.** A package is not published as a release until it
  boots, renders and is tested on the console; diagnostic builds are marked
  as such.
- Historical `Pending` sections in `0.1.1`, `0.1.0` and `0.0.1` describe the
  state at that time; current status is the “Estado vigente” section above
  and the version index below.
- `/data/pkg` keeps the active diagnostic package plus its fallbacks; the
  current set is the “Paquetes vigentes” section above (the `0.1.1bm`/`bj`
  succession is historical).

## Estado vigente (2026-11-22 — serie `by`–`ck`, sesión 2026-11-20)

> Detalle completo y criterios de lectura:
> La evidencia de esa ronda está en el historial de Git.
> La causa raíz del vídeo negro de `bw`/`bx` era la falta de
> `AV_FRAME_FLAG_KEY` en `videodec2dec.c` (evidencia REA antes/después).

- **`0.1.1by`** (`68f1a7e0b9330d337acd323a3adc5925ad40e88d5b052048dc2060756abb7fdf`,
  596.377.600 B) ✅ validado en consola: `AV_FRAME_FLAG_KEY` desde
  `key_pending`, renderer configurado, **vídeo visible**; quedaba stutter
  ~10–12 fps por PTS.
- **`0.1.1bz`** (`4d8bbc8e…`) 🧪 PTS leído de
  `OrbisVideodec2AvcPictureInfo` (validación de consola absorbida por la
  serie posterior).
- **`0.1.1ca`** (`b5d34f38…`) 🧪 trazas `PS4VIDEO Msg`,
  `OutputPicture wait/add`, `WaitForBuffer empty` (solo con
  `video-trace`).
- **`0.1.1cb`** (`55526fb4…`) 🧪 guardas `m_bStop` antes de `Configure` y
  en `ProcessDecoderOutput` (cuelgue de Stop).
- **`0.1.1cc`** (`6da0a6ad…`) 🧪 coherencia y copia GARLIC→ONION con
  `MOVNTDQA` (SSE4.1) cuando el alias cae a `WC_GARLIC`; traza
  `SetPictureParams formats frame/buffer/sw`.
- **`0.1.1cd`** (`42abc90b…`) ⛔ forzó `m_format=23` → `SHADER_NV12`
  multi-sampler (magenta); sustituido por `ce`.
- **`0.1.1ce`** (`ccea2148…`) ✅ packed NV12 correcto:
  `m_format=0`/`SHADER_PS4_PACKED` + ONION/clflush; color validado en
  capturas de consola.
- **`0.1.1cf`** (`ed547e1d…`) ✅ miniaturas y tamaños del listado
  (`st_size` del VFS en `PosixDirectory`); **guard de imagen 64 MB con
  opt-out** `/data/kodi-ps4/image-no-guard`.
- **`0.1.1cg`** (`44ecde6c…`) ✅ `cf` + default `fix_sps=0`: sin estelas
  (ghosting) en las capturas de consola.
- **`0.1.1ch`** (`5f601e45…`) ✅ NV12 directo sin `auto_scale`
  NV12→YUV420P (una copia menos por frame).
- **`0.1.1ci`** (`a0c682fa…`) ✅ present pipeline:
  `init: present pipeline, vblank lock off` (espera de flip separada del
  candado de vblank).
- **`0.1.1cj`** (`e4b447c7…`) ✅ **TLS 1.3 por defecto** (mejor que 1.2 en
  A/B; `net-tls12` pasa a fallback y se elimina) + traza de vuelos TLS
  gateada por `/data/kodi-ps4/curl-trace`: primer handshake 3,06 s (RTO
  del enlace 2,4 GHz), segundo reanudado.
- **`0.1.1ck`** (`85c827e002e84bf661c257b574d0a7b6322ab57f5ab1dae3aa5877c3b108c1ab`)
  ✅🟡 **validado en consola el 2026-11-22** (sesión
  `2026-11-22-ck-consola.md`): estable (sin crash/coredump),
  presentación 59,9–60,0 fps con `max_frame` ~17 ms, `init: present
  pipeline, vblank lock off`, JSON-RPC local sin toast, renderer
  packed configurado, speedtest WAN 3,70 Mbps con la clase de policy 1
  (el A/B de "Abierto" lo pone en contexto).
  Abierto: el speedtest LAN no conectó y **no es la clase de policy**
  (A/B ejecutado: falla igual con los defaults del sistema; el SO
  restringe app→LAN por destino/puerto, como concluyó el 18-11).
  **Hallazgo del A/B: los overrides `net-policy=1`/`net-priority=31`
  estrangulaban el WAN ×46 — 3,70 Mbps con ellos vs 171,15 Mbps con
  defaults (10 MB de cloudflare en 0,467 s); quedan eliminados y el
  barrido de clases se cierra en contra de la clase 1.** La ronda de
  vídeo
  corrió con **software `ff-h264`** porque el override `videodec2` se
  había borrado en la limpieza — gate verificado en el artefacto
  (objdump de `CDVDVideoCodecFFmpeg::Open` @0x20f610) y **restaurado**;
  falta validar 60p con `h264_videodec2` y el workload de 395 canales
  (puerta de publicación).
- **`0.1.1cl`** (`dbb4c509d1924054c5e632af83ee74d26ac24558e94c2ecdd29b63bf3da9acd3`)
  ✅ **validado en consola el 2026-11-22 22:20–22:23** (sesión
  `2026-11-22-ck-consola.md` §5, canal PVR Mega en vivo): **Videodec2
  hardware funcionando** — `CreateDecoder rc=0`, presentación 59,9 fps,
  `max_frame` 17,1 ms, `proc-cpu` 11 % (vs 117–165 % software), `flex`
  99 MB, sin crash. Speedtest WAN **217,37 Mbps** con los defaults.
  Cortes/latencia reportados = **sesión HLS del servidor**, no el
  pipeline: el token `nimblesessionid` caducó a los ~21 s (hueco de 17 s
  sin segmentos, 2 segmentos perdidos, `SyncStream -5000 µs`) y el
  arranque tardó ~46 s por `live_start_index=-6` (30 s atrás × ~6
  s/segmento). **A/B listo sin recompilar**: los knobs ya están en el
  build (`hls-live-index` / `hls-reconnect` en `/data/kodi-ps4/`);
  puesto `hls-live-index=-3` en la consola el 22-11.
  Incluye la reparación del crash handler (`uc-caller[N]` desde el
  `ucontext`, verificado en el artefacto) para el próximo CE-34878.
  Subido y verificado por descarga completa. Nota de build: `BUILD_DIR`
  ser absoluto (el script ahora lo ancla; con ruta relativa el
  `find_package(Kodi)` del addon falla de forma engañosa).
- **`0.1.1cm`** (`d0a74017fd487e879aa7a8ecb5afdce37a13d1dec4fd7026e3bf119ed23a480c`)
  🟡 construido el 2026-11-22 (serie diag de `cl` + **reuso de conexión
  HLS**): `http_multiple` pasa a knob `/data/kodi-ps4/hls-multiple`
  con **default 0** — una conexión keep-alive con un GET nuevo por
  segmento, en vez de una conexión nueva por segmento. Causa: con
  `http_multiple=1` y un setup de ~5 s (TLS+RTO del 2,4 GHz), la
  cadencia de fetch era tiempo real exacto (5,0–5,1 s por segmento de
  5 s, medido en §6) y cualquier rotación de token vaciaba el buffer
  (`stream stalled`). dps.live honra keep-alive (17 ms vs 141 ms fría,
  validado desde el host). Verificado en el artefacto (objdump:
  string `hls-multiple` en vaddr `0x34859e4`, referencia en
  `GetFFMpegOptionsFromInput` @`0x1fb8e1` con `fopen@0x1fb8ef` +
  `fscanf@0x1fb919` + check `==1`). El log reporta `multiple=on/off`.
  🧪 **Instalado y probado el 22-11 22:41**: el reuso engancha
  (`multiple=off` en el log) pero los cortes **persistieron y
  empeoraron** (29 `stream stalled`; una apertura HTTPS bloqueada
  ~35 s dentro del handshake en una ráfaga). El servidor solo publica
  ~3 segmentos vivos (15 s): cualquier conexión nueva que pague más
  vacía el buffer. No es la solución por sí solo.
- **`0.1.1cn`** (`ce53269e37faffefa5f0e360fb1c86fbb6f37b5a78389788312300f883bab2c6`,
  596.377.600 B) ⛔ **no carga vídeo remoto** — subido el 2026-11-22
  22:56. FFmpeg 9.0.2 mbedTLS reconstruido desde el tarball con la
  serie 001→018 (resusión de sesión TLS + caché de CA). **Causa**: el
  caché de CA del 018 era una copia superficial de
  `tls_ctx->ca_cert`, que `tls_close` libera siempre → use-after-free
  desde la primera conexión; las siguientes no verifican el CDN.
  **Volver a `0.1.1cl`**. Corrección `co`: transferir la cadena al
  caché y cero el `ca_cert` del contexto (o no cachear la CA), rebuild
  FFmpeg mbedTLS + relink + REA + ronda. El 016 truncado quedó
  regenerado y versionado (`src/kodi` + `port/diag/overlay`).

## Estado vigente (2026-11-19)

- **Activo en consola:** `kodi-ps4-diag.pkg` = **`0.1.1bu`**
  (`a43c0707d49ef50cb4dd0bc30e8ca55e1e66e25b34adaa1a3b7a9d0630507215`,
  596.312.064 B), **pendiente de instalar/reiniciar**. Reconstruye `bt`
  con mbedTLS + Videodec2 e incluye VSync/`SetVideoOutput`,
  `live_start_index=-6` y el log de `Configure` sin spam. SHA remoto
  verificado por descarga completa. `bt`/`bs` quedan en `dist/` como
  evidencia.
- **Evidencia `bt`:** `kodi-ps4-0.1.1bt.pkg` = `0.1.1bt`
  (`c9c38852…`, 595.722.240 B), software/OpenSSL: validó el renderer
  (`Configure: configured`, sin `SetVideoOutput failed`) y el estado
  estable a 59,9 fps con `max_frame` 17,1 ms.
- **Fallback software:** `kodi-ps4-diag-bm.pkg` = `0.1.1bm` (último
  validado, 6 hilos; SHA `7e010990…`).
- **Fallback OpenSSL:** `kodi-ps4-diag-bj.pkg` = `0.1.1bj` (OpenSSL,
  HLS prefetch y caché de imágenes). `bq`/`br` se retiraron de consola
  y `dist/`; `bk`/`bl`/`bn`/`bo`/`bp` ya estaban retirados.
- **mbedTLS A/B:** `bk`/`bl` confirman `PS4TLS backend=mbedTLS/3.6.2`,
  pero el TLS del M3U sigue en **10,2 s** frente a 10,15 s con
  OpenSSL. No hay mejora de latencia; el retardo es de red/pérdida.
- **CA de FFmpeg:** `bk` fallaba con `MBEDTLS_X509_BADCERT_NOT_TRUSTED`
  porque `libavformat/tls_mbedtls.c` ignoraba `SSL_CERT_FILE`.
  Corregido en `016-ffmpeg-all-tls-mbedtls-ca-env.patch`; `bl`/`bm` ya
  abren el HLS.
- **Benchmark:** el PC descarga un segmento de 958.800 B en 0,18 s
  (5,3 MB/s); la PS4 tiene 2,6 MB/s de LAN y el canal pide 1,53 Mbps.
  El ancho de banda no es el cuello de botella.
- **Vídeo:** con 12 hilos el decoder software va a ~0,73× real y el
  error de audio crece a −16,9 s (cámara rápida + freeze). Con 6 hilos
  (`bm`) el error inicial baja a −1,0 s y el `flex` sube a ~91 MB, pero
  a los 14 min vuelve a −76 s (~0,865× real). `bq` crea el decoder
  hardware (`h264_videodec2`, NV12), `br` corrige NO_PICTURE y ya
  entrega `out fmt=0x0 1920x1088 pitchB=1920`, y `bs` corrige/
  instrumenta `CRenderManager::Configure` para que el renderer no se
  salte el canvas. La prueba con audio llega a `OnAVStarted`/
  `VideoFullScreen`, pero el renderer seguía sin configurarse; `bs`
  está pendiente de probar tras reiniciar Kodi.
- **Red:** la PS4 paga ~5,5 s por petición HLS; el proxy LAN del PC
  (`tools/hls-lan-proxy.py`, HTTP/1.1 + `HEAD`) responde en 0,35 s.
- **Cierre 2026-11-19:** detalle en
  La evidencia de esa ronda está en el historial de Git.
- **Siguiente:** reiniciar Kodi con `bs`, probar
  `test-1080p60-audio.mp4` y comprobar
  `CRenderManager::Configure: renderGUI=...`; después, Mega por el proxy
  y el vsync/`SetVideoOutput`.

### Serie reciente (2026-11-18/19)

| Versión | Fecha | Estado | Resumen |
|---|---|---|---|
| `0.1.1bx` | 2026-11-19 | 🧪 diagnóstico frame; subida cancelada; local; no instalar aún | `bw` + trazas `PS4VIDEO` (`/data/kodi-ps4/video-trace`) en `AddData`/`receive`/`SetPictureParams`/`GetPicture`/`OutputPicture`/`CRenderManager::Configure`; `DeleteRenderer` deja `STATE_UNCONFIGURED` (también con renderer nulo) y `Configure` no retorna con renderer nulo. SHA `6174e72c…`, 596.377.600 B. Objetivo: localizar si el frame NV12 se pierde antes de `GetPicture` o en el `Configure` del renderer. Sin coredumps. |
| `0.1.1bw` | 2026-11-19 | 🧪 probado; **Videodec2 local negro**; usar `bv` para vídeo | `bu` + **curl multi**: mbedTLS + Videodec2 (`build/kodi-ps4-mbedtls`) + share DNS/SSL session + `Stat`/`Exists` por el multi de la sesión. Enlace con `LIBRARY_PATH=$HOME/kodi-deps-ps4-mbedtls{,3}/lib` porque el `link.txt` del árbol no incluía el `-L`; el binario conserva los 14 símbolos de Videodec2 y no tiene `SHARE 5`. SHA `0ccf2130…`, 596.312.064 B. Subido como `kodi-ps4-diag-bw.pkg` y verificado por descarga completa. **Ejecutándose:** PVR directo, `Curl: shared DNS and TLS session cache enabled`; `Stat` 10,954 s + `Open` con `fd=-1`/`conns=0`. Canales `redirector.rudo.video` → `jireh-*.dps.live`: FFmpeg falla con `mbedtls_ssl_handshake -0x4e` (`NET_SEND_FAILED`); la misma URL responde desde el PC (302 → 200, master 1.315/2.089 B). No es el curl de Kodi; siguiente frente: TLS 1.2/reintento en FFmpeg. Sin coredumps. **Vídeo local:** `CreateDecoder OK` y `out fmt=0x0 1920x1088`, pero sin `LinuxRendererGLES::Configure`/`OutputPicture`; `CalcDropRequirement` cada segundo y `glshim` `draws/frame 0.0`; `flex=98 MB`, iconos diferidos por la guarda de imagen de 128 MB (`TV48.db` 395/396 con `sIconPath`). `bv` (software) configura el renderer. No usar `bw` para vídeo hasta corregir Videodec2. |
| `0.1.1bv` | 2026-11-19 | 🧪 red validada; workload 395 pendiente (directo) | Build OpenSSL + **H.264 software** (`Videodec2 requested but not built` en este build tree) con **curl multi**: share global solo DNS + SSL session; `Stat`/`Exists` ejecutan el HEAD por el multi de la sesión (`multi_add_handle`/`multi_perform`/`multi_info_read`/`multi_remove_handle`) y dejan la conexión en su `conn_cache` para el `Open`. Sin `CURL_LOCK_DATA_CONNECT` (no soportado entre hilos). Incluye VSync/`SetVideoOutput`, `live_start_index=-6` y el renderer NV12 (validado con H.264 software; `LinuxRendererGLES::Configure: configured 1920x1080`, 59,9 fps estables). Empaquetado como `kodi-ps4-diag-bv.pkg`; no sustituye a `bu` hasta cerrar el workload. **Validado en consola:** `Stat` 10,6 s (un handshake) + `Open` 170 ms con `fd=-1`/`conns=0`; ≈10 s ahorrados. Sin coredumps, sin `alloc-fail`, `flex` 147–175 MB. El proxy LAN está retirado (host quemado); la consola usa directo y el playlist `mega-direct.m3u`. Pendiente el workload de 395 canales en directo. SHA `3eb836c4…`, 595.656.704 B, `FGNM00012`. |
| `0.1.1bu` | 2026-11-19 | 🧪 pendiente de instalar/reiniciar | `bt` reconstruido con **mbedTLS + Videodec2** (`build/kodi-ps4-mbedtls`); incluye el VSync/`SetVideoOutput`, `live_start_index=-6`, el log de `CRenderManager::Configure` solo al configurar y el `glshim` sin muestreo de CPU en el bucle. `bt` se había compilado con OpenSSL/software (`Videodec2 requested but not built`) y sirvió para validar el renderer. SHA `a43c0707…`, 596.312.064 B, `FGNM00012`. |
| `0.1.1bt` | 2026-11-19 | 🧪 evidencia (software/OpenSSL) | Primera validación del renderer: `LinuxRendererGLES::Configure: configured 1920x1080 fps=30`, sin `SetVideoOutput failed`, `max_frame` 17,1 ms en estado estable. Compilado sin Videodec2 (`Videodec2 requested but not built`); sustituido por `bu`. SHA `c9c38852…`, 595.722.240 B. |
| `0.1.1bs` | 2026-11-19 | 🧪 pendiente de validar | `br` + configuración del renderer: `CRenderManager::Configure` ya no retorna solo porque `m_bRenderGUI` sea false; si el renderer no está configurado, sigue y configura. Logs INFO de `renderGUI`/`appGUI`/`state`/`fmt`/`fps`, de `WaitForBuffer` al pasar a GUI off y de `LinuxRendererGLES::Configure`/`RenderUpdate`. Objetivo: que el canvas NV12 se cree y se presente. SHA `0929a464…`. |
| `0.1.1br` | 2026-11-19 | 🧪 pendiente de validar | `bq` + **NO_PICTURE no fatal**: `0x811d0303` es el mapeo de `ORBIS_VDEC_CORE_ERROR_NO_PICTURE` (`0x80c00010`) en el wrapper de Videodec2 (REA: `0x15a0` tabla `0x36a4`, VdecCore `0x2210` estado 25 → `0x25bc`). El código anterior hacía `Reset` en cada NO_PICTURE y descartaba el DPB; `br` devuelve 0 sin reset y sigue alimentando AUs. También sube a ERROR los logs únicos de `first AU`, `no picture yet` y `out fmt` (el hilo de vídeo filtra INFO). SHA `7606876b…`. |
| `0.1.1bq` | 2026-11-19 | 🧪 probado, decoder creado | Fix del crash de `bp`: `sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_VDECCORE)` + logs de direcciones. Resultado: `QueryComputeMemoryInfo rc=0` (`cpuGpu=4.805.120`), `AllocateComputeQueue rc=0` (`q=0x210d4c500`), `QueryDecoderMemoryInfo rc=0` (cpu 32 MB, gpu 32,9 MB, cpuGpu 27,7 MB, fb 3,35 MB), `CreateDecoder rc=0` (`dec=0x210f54000`) y `Updated codec: ff-h264_videodec2`. Pero `Decode` devuelve `0x811d0303` (NO_PICTURE) y el código resetea; la pantalla queda negra. Sin crash, sin OOM, GPU sana. SHA `e7b591e2…`. |
| `0.1.1bp` | 2026-11-19 | 🧪 probado, localizó el crash | `bo` + logs INFO de `QueryComputeMemoryInfo`, `AllocateDirectMemory`/`MapDirectMemory`, `AllocateComputeQueue` (rc, tamaños, pipe/queue), `QueryDecoderMemoryInfo` y `CreateDecoder`, y override `/data/kodi-ps4/videodec2-queue` (`pipe queue`). El log termina en `QueryComputeMemoryInfo start thisSize=24`: el fallo está dentro de la API, no en la asignación. SHA `6e081821…`. |
| `0.1.1bo` | 2026-11-19 | 🧪 probado, pendiente fix | `bn` + mitigación del crash: 2 workers de imagen, guarda de 128 MB activa por defecto, `CURLSH` DNS off por defecto (`/data/kodi-ps4/curl-share`), log de `JobWorker type/ptr` y logs INFO de Videodec2 (`init start`, `compute queue`, `CreateDecoder`, `first AU`, `out fmt`). Prueba: `0x80020002` es **ENOENT** (el sandbox no expone `/system`); solo el nombre corto carga el wrapper. Símbolos resueltos, crash **antes de `compute queue OK`**; frame de 10,5 s, `flex=152 MB`; el `JobWorker` era un thumbnail y el worker del módulo reutiliza el TID. SHA `2e56e2e9…`. |
| `0.1.1bn` | 2026-11-19 | 🧪 activo, crash | `bm` + decoder **`h264_videodec2`** (wiliwili/Moonlight): `libSceVideodec2`, NV12, memoria directa ONION/GARLIC, SPS `num_ref_frames=1` y toggle `/data/kodi-ps4/videodec2`. Primer test: selecciona el decoder y el `kodi.log` termina; `SIGSEGV rip=0xbd rsp=0x3f` en el `JobWorker` 36523297856, misma firma que 20:52/22:06 sin Videodec2; **no atribuido**. SHA `8a8c4a9d…`. Plan: `docs/PLAN-2026-11-19-CRASH-VIDEODEC2.md`. |
| `0.1.1bm` | 2026-11-19 | 🧪 software | `bl` + `/data/kodi-ps4/video-threads` (1..16). Con 6 hilos el error de sync inicial baja a −1,0 s y el `flex` sube a ~91 MB, pero a los 14 min vuelve a −76 s (~0,865× real): no es una solución, solo retrasa la degradación. SHA `7e010990…`. |
| `0.1.1bl` | 2026-11-18 | 🧪 validado (CA) | mbedTLS 3.6.2 + curl 8.20 + FFmpeg mbedTLS, con `016-ffmpeg-all-tls-mbedtls-ca-env.patch` (`SSL_CERT_FILE`). Abre Mega; el TLS del M3U sigue en ~10 s. SHA `d8b19bad…`. |
| `0.1.1bk` | 2026-11-18 | ⛔ obsoleto | Primer mbedTLS completo. FFmpeg ignoraba `SSL_CERT_FILE` y el HLS fallaba con `BADCERT_NOT_TRUSTED`. Sustituido por `bl`. SHA `6b598453…`. |
| `0.1.1bj` | 2026-11-18 | 🟢 fallback | OpenSSL + caché de imágenes restaurada (4 workers, guarda de 128 MB opt-in) + HLS `http_persistent`/`http_multiple`/`live_start_index=-3`/`reconnect=0`. SHA `9548257f…`. |
| `0.1.1bi` | 2026-11-18 | 🧪 diagnóstico | HLS prefetch persistente/múltiple, `max_reload`, `m3u8_hold_counters` y `reconnect=0` por defecto. |
| `0.1.1bg` | 2026-11-18 | 🧪 diagnóstico | `CURLSH` DNS compartido, 2 workers de imágenes, `SoPolicy`/`SoPriority` en FFmpeg y linealización sRGB del swapchain. |

## Version index

| Version | Date | Status | Summary |
|---|---|---|---|
| `0.1.1aw` | 2026-11-17 | 🟡 uploaded, verified | `0.1.1av` + HTTPS/CA isolation: `CURLOPT_CAINFO` to `/data/kodi-ps4/one-ca.pem` (one 938 B cert) so libcurl's temporary store does not parse the full bundle before `PS4TlsCtxCallback` installs the shared store, and a `no-verify` flag that disables peer/host verification for the local self-signed HTTPS A/B. Run 16:06 local HTTPS: **no crash**, `flex=182 MB`, but `FillBuffer rc=2` at 20 s and no request reached the local server (socket created). WAN HTTPS still crashes with the 170 MB CA drop. SHA `7f4843f5…`; full-download verified; only package in `/user/data/pkg`. |
| `0.1.1av` | 2026-11-17 | 🟡 uploaded, verified | `0.1.1at` + `au` handler fix (restores `SIG_DFL` instead of `_exit`, so the original SIGBUS/SIGSEGV reaches the system coredump) + `PS4HTTP` canaries in `CCurlFile::CReadState`: lifetime magic `PS4CURL1`, `bad-state` checks, and logs in `Connect`/`FillBuffer`/`HeaderCallback`/`WriteCallback`/`Disconnect`. Targets the post-TLS-1.3 SIGSEGV in the curl thread (`rip=0x20e514e70`, heap) seen after `script.logviewer` was disabled. SHA `d55d7b16…`; run showed no `PS4HTTP header/cb` and a 170 MB flex drop during TLS. |
| `0.1.1at` | 2026-11-17 | 🟡 uploaded, verified | `0.1.1as` + SIGBUS fix: `memalloc`/arena minimum 16-byte alignment (2 B/texel contract preserved) with `mem: misaligned section` check; thread stack guard page `PROT_NONE` + `PS4STKCN` canary; crash handler also installs kernel signal 10 (`SIGBUS-PS4`) and writes `crash-regs` before the backtrace; periodic memory guard no longer destroys HW textures; `FreeUnusedTextures` fences with `SyncGPU()` and `glFinish()` waits the pending flip. Targets the ~6.4 s `ExceptionCode=10` system kill of `as`. SHA `27ef0d46…`; run 14:44/15:03 found script.logviewer/curl follow-ups. |
| `0.1.1as` | 2026-11-17 | 🟡 uploaded, verified | `0.1.1ar` + heap reserve split into 512 × 64 KiB chunks (even, freed in reverse order so they feed the small sbrk heap), `PS4PAGE` virtual-map lines (stack/heap/data flags), `alloc-fail` with `rsp/rbp/caller`, PVR/EPG phase markers, `mem-map` enabled, and 2-byte minimum alignment/padding in `memalloc`/texture/FBO/XBT. Targets the 72 B `alloc-fail` at `flex=66 MB`. Full-download SHA verified; run 14:03 died at ~6.4 s with `ExceptionCode=10` (SIGBUS). |
| `0.1.1ar` | 2026-11-17 | 🟡 uploaded, verified | `0.1.1aq` + shared `X509_STORE` built once from the 118-cert `cachedCaCertsBlob` and installed in every `SSL_CTX`; PS4 no longer passes `CAINFO`/`CAINFO_BLOB` per easy handle. Run 13:17: `ca-mode shared=1`, `PS4TLS phase=ctx`/`handshake-start`/ClientHello 512 B, no 196 MB CA spike. Remaining: `alloc-fail size=72 flex=66 MB` in `CPVRChannelGroups`/EPG, SIGABRT. |
| `0.1.1aq` | 2026-11-17 | 🟡 uploaded, verified | `0.1.1ap` + `pvr.iptvsimple` `FileUtils::GetFileContents` fix (stop on `Read() <= 0`, 64 MB cap) and selective `texture-defer` (50 ms cache, packed <= 64 KB still load, `bad_alloc` caught). Fixes the M3U/EPG error that drained `flex` to 1 MB and removed the selection boxes. `ca-file` removed from the console. REA-audited, uploaded as `kodi-ps4-diag-new.pkg`, full-download SHA verified (`80884d5e…`), renamed to `kodi-ps4-diag.pkg`. Console test 12:51 still failed at M3U before TLS and dropped flex to 1 MB; coredump `FGNM00012_1794930702`. |
| `0.1.1ap` | 2026-11-17 | 🟡 uploaded, verified | `0.1.1ao` + canaries: kernel reserve `PS4KRESE`, `memalloc` section `PS4MSECT` (requested size + 8 B), texture/FBO `PS4TEXCN` (`bytes + 8`), XBT `PS4XBTCN` (`Packed/Unpacked + 8`), and `__wrap___stack_chk_fail` (`PS4STACK canary-fail`) with the shim built `-fstack-protector-all`. REA-verified, uploaded as `kodi-ps4-diag-new.pkg`, full-download SHA verified (`5e801ac4…`), renamed to `kodi-ps4-diag.pkg`. Console run 12:17: M3U error drained flex to 1 MB, all XBT textures failed (no selection boxes) and coredump `FGNM00012_1794928676`; canaries silent (OOM, not buffer overflow). |
| `0.1.1ao` | 2026-11-17 | 🟡 uploaded, verified | `0.1.1an` + dual reserve **32 MB heap + 32 MB kernel** (`PS4HRESE` canary kept), `texture-defer` when `flex < 64 MB` in `CTextureBundleXBT::ConvertFrameToTexture`, `mem-map` 512 probes, and `TCP_INFO` at `ServerHello`/`Finished` (`SSL_get_fd` + thread-local fallback). Uploaded as `kodi-ps4-diag-new.pkg`, verified by full download (SHA `f5b39bc3…`, 592.969.728 B), renamed to `kodi-ps4-diag.pkg`. Console run 11:36 passed Home, then produced coredump `FGNM00012_1794926168` without a new `crash.log` entry. |
| `0.1.1an` | 2026-11-16 | 🟡 tested (partial) | `0.1.1am` + dual emergency reserve (16 MB libc heap via `malloc` + 48 MB kernel flexible mapping), `operator new` releases the heap reserve first; crash handler logs `rip/rsp/rbp/rax/cr2/si_code`; keeps lazy `CAddonRepos`, TLS trace and GUI-thread guard. Verified by full remote download (SHA `a4f424ce…`), renamed to `kodi-ps4-diag.pkg`. Test 22:06: `init-heap`/`release-heap`/`release` work; `Home.xml` 72 B passed; next failure is a 9025 B `CTextureBundleXBT` texture with `flex=40 MB`. 16 MB heap is not enough. |
| `0.1.1am` | 2026-11-16 | 🟡 uploaded, verified | `0.1.1al` + lazy `CAddonRepos` in `CAddonInstallJob::Install` (created only when a dependency is missing), `SSL_CB_HANDSHAKE_DONE` and `TCP_INFO` trace. Verified by downloading the temp file (SHA `1ba52475…`, 592.969.728 B), then renamed to `kodi-ps4-diag.pkg`. Console test pending. |
| `0.1.1al` | 2026-11-16 | 🟡 uploaded, verified | `0.1.1ak` + `PS4TLS` handshake trace (`/data/kodi-ps4/tls-trace`), `tlsgroup`/`tlscipher`/`tlsreused`/`tlsverify`, and `IsGUIThread` guard so workers never call `FreeResources`/`FreeUnusedTextures`. Adds `PS4MEMMAP tag=alloc-fail`. Remote SHA `cfcb6db3…`, 592.969.728 B; console test pending. |
| `0.1.1ak` | 2026-11-16 | 🟡 uploaded, verified | `0.1.1aj` + kernel flexible reserve (`sceKernelMapFlexibleMemory`/`sceKernelMunmap`) and `__wrap_pthread_create` retry after releasing it. Fixes the immediate 34878 where `pvr.iptvsimple` could not create its thread with `flex=0`. Remote download verified: SHA `75810d95…`, 592.969.728 B. Console test pending. |
| `0.1.1aj` | 2026-11-16 | 🟡 uploaded, verified | Pre-playback Home/PVR release (`ai`), `PS4CrashHandler` siginfo validation, and addon-install release-first guard (abort only if `flex` stays <64 MB). Upload verified by full remote download: SHA `a48f2faa…`, 592.969.728 B. Console test pending (superseded by `ak` for the immediate 34878). Full addon support is the product goal (`docs/ADDONS-SUPPORT.md`); the guard is temporary. |
| `0.1.1ai` | 2026-11-16 | 🧪 built | Pre-playback Home/PVR release when `flex < 192 MB`; folded into `aj`, not uploaded. |
| `0.1.1ah` | 2026-11-16 | 🟡 tested | Initial-crash fix: 64 MB flexible emergency reserve released/retried by `operator new` (≤4 MB), and `CImageLoader` defers large images when `flex < 128 MB`. Tested 14:03: the 24/504 B crash no longer terminates, but Home/PVR widgets still drain `flex` to 0 and H.264 decode fails with OOM. |
| `0.1.1ag` | 2026-11-16 | ⛔ obsolete | 4→2 guards: `glTexSubImage2D` rejects `format/type` vs `t->bpp` and `unpack_row_length < width`; `glTexImage2D` validates `rowlen`. Replaced by `0.1.1ah` for the 395-channel flexible-memory crash; guards remain. |
| `0.1.1af` | 2026-11-16 | ⛔ obsolete | CA blob-only + 64 KiB net pool; replaced by `0.1.1ag` because of the 24/504 B flexible-memory crash in `CGUIControlFactory::Create`. Not release. |
| `0.1.1ae` | 2026-11-16 | ⛔ obsolete | Diagnostic: `memalloc` keeps small allocations at their requested alignment and uses 64 KiB only for large sections; fixes the `gmem_used=389 MB/7 blocks` seen in `0.1.1ac` with 395 logos. Not release. |
| `0.1.1ad` | 2026-11-16 | ⛔ obsolete | Diagnostic: 64-shard allocation map ... VFS SQLite ...; uploaded, but the 64 KiB section alignment made `gmem_used=389 MB/7 blocks` under 395 logos. `0.1.1ae` fixes it. Not release. |
| `0.1.1ac` | 2026-11-16 | ⛔ obsolete | Diagnostic map fix: 2^19 slots + 64-probe cap; `0.1.1ab` had filled 2^17 and stalled Home 92 s. Not release. |
| `0.1.1ab` | 2026-11-16 | ⛔ obsolete | Diagnostic: `memalloc` block sizing/cleanup, `munmap`, coalescing and `gmem_used/free` counters; live-allocation map by caller; `mem.log` rotation and `rssmax`; per-session shim log. Not release. |
| `0.1.2` | 2026-11-16 | 🗄️ archived | First vanilla release candidate from `port/`: clean 12 patches + PVR built-in, CA file-only, screenshot, 4:2:2 and MSS. No canaries. |
| `0.1.1aa` | 2026-11-16 | ⛔ obsolete | CA file-only A/B (`ca-file`), repo delay/skip, PVR persist/guard markers and timestamps; rebuilt after the `/tmp` loss. Includes WIP 0013; not release. |
| `0.1.1z` | 2026-11-15 | 🧪 uploaded | `mem-canary`/`thread-canary`/`alloc-fail` and curl/OpenSSL error buffer; no release. |
| `0.1.1y` | 2026-11-15 | 🧪 diagnostic | Restores the built-in `pvr.iptvsimple` linkage and `DllAddon::SetBuiltinFunctions`; PVR was failing because the clean 11-patch series dropped the add-on from the executable. |
| `0.1.1x` | 2026-11-15 | 🟡 uploaded | Real `glReadPixels` (GPA detile) and registered GLES screenshot surface; PVR planar 4:2:2/4:4:4 uses three LUMINANCE planes instead of interleaved UV. |
| `0.1.1w` | 2026-11-15 | 🟡 uploaded | Snapshots VBO/client vertices and indices before the deferred GNM present (text flicker); clear variants re-apply the dirty scissor after `setupviewport`; more gamepad/media-remote keys. |
| `0.1.1v` | 2026-11-15 | 🟡 superseded | Applies the dirty-region scissor to `glClear` and clamps `glScissor`; keeps u's flip wait and 256 KiB buffers. |
| `0.1.1u` | 2026-11-15 | 🟡 superseded | Waits for the submitted VideoOut flip (tearing/flicker fix) and returns to 256 KiB buffers; keeps `fix67`/TLS 1.2. |
| `0.1.1t` | 2026-11-15 | ⛔ obsolete | Reapplied `fix67`; 1 MiB buffers pushed flex to 56 MB and a 224 B string crashed. |
| `0.1.1s` | 2026-11-15 | ⛔ obsolete | TLS 1.2 max + 1 MiB buffers + `tlsver`; crashed with 960 B `CSkinVariableString`. |
| `0.1.1r` | 2026-11-15 | 🗄️ archived | Crash handler pre-open, safe memory guard, `direct` metric, 16 MB alloc threshold; 24 min stable session. |
| `0.1.1q` | 2026-11-15 | ⛔ obsolete | Alloc trace, `fix68` guard, Python socket `sitecustomize`; diagnostic SIGSEGV. |
| `0.1.1p` | 2026-11-15 | ✅ fallback | P0/P1 render + network canary (off by default); P0/P1 validated. |
| `0.1.1o` | 2026-11-15 | ✅ validated | P0 font atlas + P1 NV12 RG8 4→2 B; 59.9 fps. |
| `0.1.1n` | 2026-11-14/15 | 🧪 diagnostic | Scissor after video, MSS 1400, crash handler; rebuilt package. |
| `0.1.1m` | 2026-11-14 | ✅ release | PSSL reflection names fixed; menu and small text clean; no canaries. |
| `0.1.1l` | 2026-11-14 | 🧪 canary | PSSL reflection fix; menu visible. |
| `0.1.1k` | 2026-11-14 | 🧪 canary | Magenta limited to 4 frames; clear counters. |
| `0.1.1j` | 2026-11-14 | 🧪 canary | Texture/sampler/magenta probes; scanout confirmed. |
| `0.1.1i` | 2026-11-14 | 🧪 canary | Render sequence canary; present/flip confirmed. |
| `0.1.1h` | 2026-11-14 | 🧪 diagnostic | Client-side vertex arrays and 8-bit index expansion; black-screen attempt. |
| `0.1.1g` | 2026-11-14 | 🧪 diagnostic | Orphan lock cleanup + 10 s busy limit; first boot to `MyVideoNav`. |
| `0.1.1f` | 2026-11-14 | ✅ validated | Visible title `KODI`; catalog query. |
| `0.1.1e` | 2026-11-14 | ✅ validated | `temp_store=MEMORY`; repository catalog OK. |
| `0.1.1d` | 2026-11-14 | ✅ validated | Addon memory + SQLite cache; GUI 59.9 fps. |
| `0.1.1` | 2026-11-14 | ✅ base | RC2 hardening: PSSL bounds, FFmpeg IPv4, shader blobs. |
| `0.1.0` | 2026-11-14 | 🟡 base | RC2 rebase; console validation moved to 0.1.1d. |
| `0.0.1` | 2026-11-14 | ✅ first | First versioned repository release; build/privacy tooling. |

## [0.1.2] — 2026-11-16 — 🟡 vanilla release candidate

### Contents

- `port/`: `0001–0012` (clean RC2) + `0013` with **only**:
  - PVR built-in (`CMakeLists.txt`, `AddonDll.cpp`, `DllAddon.h`).
  - CA file-only on Orbis (`CurlFile.cpp`: no `CURLOPT_CAINFO_BLOB`).
  - `CScreenshotSurfaceGLES` registration.
  - YUV 4:2:2/4:4:4 planes and scissor restore.
  - `TCP_MAXSEG=1400` in the curl socket.
- **0 overlay, no canaries, no crash handler, no memory guard, no
  profiler, no `repo-delay/skip`, no `ca-file` flag.**
- Verified: `ADDON_Create 0x11e3050`; `strings` shows 0 hits for
  `PS4MEM tag=`, `THREAD create`, `/data/kodi-ps4/ca-file`,
  `repo-skip`, `alloc-fail`, `PS4AllocTrace`, `PS4MemCanary`.

### Package

SHA-256 `44dd546e7ae8e8da2dc3bce2652a72c56add92fb18a524775cc11b6ae7c0e17b`,
592.969.728 bytes, uploaded to `/data/pkg/kodi-ps4-0.1.2.pkg`.

### Open

- `FGNM00012_1794837596` (10:59, `0.1.2`): `reason`/`ExceptionCode`
  `0xA002031A`, 5.9 s. `kodi.log` ends at `Home.xml` + PVR create + M3U
  start; the release has no handler, so there is no app trace. The
  `aa` reference `FGNM00012_1794836183` is the same Home/PVR
  `bad_alloc` (48 B in `CGUIControlFactory::GetConditionalVisibility`).
  The glshim log shows no GPU error; `0xA002031A` is the system code for
  the abrupt abort, not a new renderer bug.
- `Home.xml` still consumes **322 → 78 MB** with the 395-channel test
  data. The vanilla clean series lacks the WIP add-on manager/repo memory
  tuning; **use `0.1.1r` (fallback) for the 395-channel test data**, or
  reduce Home widgets/channel logos for `0.1.2`. This is user data, not a
  port behaviour.
- `SkinVariable` (`fix67/68`) is **not** in the release (pending
  exception review).
- `0.1.1ac`/`0.1.1ad` are the diagnostic packages with
  canaries/crash handler; `0.1.1aa`/`0.1.1ab` were retired.

## [0.1.1aw] — 2026-11-17 — 🧪 HTTPS local, CA mínimo y no-verify

### Diagnóstico

Con `av`, `script.logviewer` desactivado y `tls-trace` off:

- HTTP local (`http://192.0.2.10:8001/CL.m3u`) mantiene `flex`
  ~182 MB y es estable.
- HTTPS (`m3u.cl` TLS 1.3 y `tls-v1-2.badssl` TLS 1.2) hace caer
  `flex` de **189 MB a 18 MB** al abrir TLS, con el mismo SIGSEGV
  (`rip=0x1a2f4bb`, fault `0xffffffff00000000`) en el hilo curl.
- `PS4HTTP` solo registra `connect`; no hay `header`/`cb`: el fallo es
  antes de la primera cabecera HTTP.
- Quitar `tls-trace` no cambia el crash: no son las callbacks.
- `mem-map` live=21 MB/untracked=0: los 170 MB son `malloc`/OpenSSL/CA,
  no `operator new`.
- `ca-mode shared=1` pero libcurl/OpenSSL probablemente parsea el
  bundle por defecto antes de que `PS4TlsCtxCallback` instale el store
  compartido.

### Changes

- `CURLOPT_CAINFO` a `/data/kodi-ps4/one-ca.pem` (938 B, un
  certificado) cuando el store compartido está activo: el store
  temporal de curl es mínimo y el callback lo sustituye por el
  completo.
- Flag `/data/kodi-ps4/no-verify` para desactivar
  `CURLOPT_SSL_VERIFYPEER`/`VERIFYHOST` (A/B del coste de
  verificación/CA).
- Logs `PS4TLS ca-file one-ca.pem` y `PS4TLS no-verify`.
- Prueba de aislamiento: HTTPS local
  `https://192.0.2.10:8443/CL.m3u` con certificado autofirmado
  (SAN IP) y `no-verify`, para separar el firewall/DPI/certs de la WAN
  del stack OpenSSL/curl del port.

### Package

SHA-256
`7f4843f551a0f2d5f2d461e1650a4627d8d5e410b5e920e816fd0190f4e11317`,
592.969.728 B; `PkgTool.Core pkg_validate` OK. Subido como
`kodi-ps4-diag-new.pkg`, verificado por descarga completa y renombrado
a `/user/data/pkg/kodi-ps4-diag.pkg`; único paquete en consola. Run
16:06 local: sin crash y `flex=182 MB`, pero `FillBuffer rc=2` a los
20 s y sin petición en el servidor; WAN HTTPS sigue con el pico de
170 MB y SIGSEGV.

### Open

- El run 16:06 con HTTPS local **no crasheó** (`flex=182 MB`), pero
  `FillBuffer rc=2` a los 20 s y el servidor no recibió petición de la
  PS4; el socket se creó (`PS4NET phase=sock fd=41`). Repetir en el
  puerto 8001/TLS 1.2 y revisar firewall/`accept`.
- Si el HTTPS local funciona: el stack TLS del port está bien; el
  problema es WAN/firewall/certs o la diferencia con el navegador
  (proxy, IPv6, HTTP/2, User-Agent).
- Si el HTTPS local también crashea: el fallo es OpenSSL/curl/CA del
  port; medir mappings flexibles y no solo `operator new`.

## [0.1.1av] — 2026-11-17 — 🧪 curl post-TLS y canarios HTTP

### Diagnóstico

Con `script.logviewer` desactivado y la guarda a 64 MB, el crash ya no
es Python ni la guarda: ocurre en el **hilo curl** inmediatamente
después de completar TLS 1.3 (`handshake-done`, x25519, AES-256-GCM,
`verify=0`). `crash-regs signal=11(SIGSEGV)` da `rip=0x20e514e70`
(dirección de heap), `rsp=0`, `rbp=0x2b`: salto a un callback/puntero
corrupto. El `ExceptionCode=12` del klog es el SIGSYS secundario de
`_exit(139)`.

### Changes

- **Handler (`au`)**: restaura `SIG_DFL` y retorna en vez de `_exit`;
  instala también la señal 12. El coredump del sistema conserva la
  señal original.
- **`PS4HTTP`** en `CCurlFile::CReadState`:
  - canario de vida `m_ps4Magic` (`PS4CURL1`) y comprobación
    `bad-state` en `WriteCallback`/`ReadCallback`/`HeaderCallback`;
  - logs en `Connect`, `FillBuffer`, `HeaderCallback`,
    `WriteCallback` (`cb`/`cb-done`, `amount`, `overflowSize`,
    `overflow`) y `Disconnect`.
- `script.logviewer` sigue desactivado en consola; `memory-guard-mb=64`.

### Package

SHA-256
`d55d7b162ffd075ddc32dd3375d50a6cf098b741e1d531be0f8a03720057ed29`,
592.969.728 B; `PkgTool.Core pkg_validate` OK. Subido, verificado por
descarga completa y renombrado a `kodi-ps4-diag.pkg`. Runs 15:18/15:29:
`PS4HTTP connect` sin `header`/`cb`; `flex` 189→18 MB durante TLS y
SIGSEGV antes de la primera cabecera. `av` descartó UAF del
`CReadState` y overflow del callback en ese punto.

### Open

- `av` mostró `connect` sin `header`/`cb`; el fallo no es UAF del
  `CReadState` ni overflow del callback en ese punto.
- El pico de 170 MB durante TLS y el SIGSEGV pasan a `aw` (CAINFO
  mínimo/`no-verify` y HTTPS local).
- Si aparece `bad-state`, el `CReadState` se liberó mientras curl lo
  usaba.
- A/B HTTP/1.1 o M3U local si no se llega al callback.

## [0.1.1at] — 2026-11-17 — 🧪 SIGBUS, alineación 16 y estacas

### Diagnóstico

El run `as` de las 14:03:52 murió a los 14:03:59 (6,4 s) sin
`crash.log`. El klog de GoldHEN da `ExceptionCode=10`,
`IsProcessKill=True`, `reason=0xa` y `AppCrash`; los headers de Orbis
derivados de musl definen `SIGBUS=7`, pero el kernel reporta el bus
error como **10**, así que el handler de Kodi no lo veía.

La causa es la alineación que introdujo `as`: `takevmem()` alineaba
las secciones pequeñas a 2/4 B. El binario `as` lo muestra en
`0x51630` (`cmp rdx,3`/`cmovae`, mínimo 2). Los buffers de vértices
usan 4 B y `movdqa`/`movaps` sobre ellos produce SIGBUS en FreeBSD.
`ar` usaba 64 KiB y no fallaba; el `alloc-fail` de 72 B era otro
camino.

### Changes

- `MEM_MIN_ALIGN=16` en `memalloc` y en el arena de frame; los
  traductores mantienen 2 B/texel y tamaños pares. `memalloc_alloc`
  rechaza secciones desalineadas (`mem: misaligned section`).
- Página guarda `PROT_NONE` + canario `PS4STKCN` en el extremo bajo de
  cada pila de hilo, con `THREAD guard`/`guard-exit` en `thread.log`.
- El handler instala también la señal 10 y escribe
  `crash-regs signal=10(SIGBUS-PS4)` **antes** del backtrace, con
  `si_code`, `si_addr`, `rip/rsp/rbp/rax/cr2`; `altstack` alineado a
  64 B.
- La guarda periódica ya no destruye texturas HW; deja
  `guard-texture-free-skipped`. `CTextureMap::SyncGPU()` drena los
  frames y `CGUITextureManager::FreeUnusedTextures()` lo llama antes
  de `delete` (`texfree-before/after`).
- `glFinish()` espera el flip pendiente del pipeline sin presentar un
  frame incompleto.

### Package

SHA-256
`27ef0d46723595854ad855b82aab6ec62f8e6562438a223a6bc6c6ba3d193460`,
592.969.728 B; `PkgTool.Core pkg_validate` OK. Subido como
`kodi-ps4-diag-new.pkg`, verificado por descarga completa y renombrado
a `/user/data/pkg/kodi-ps4-diag.pkg`; es el único paquete en la consola
y el `as` anterior se borró del FTP. **Prueba en consola pendiente.**

### Open

- Confirmar que no vuelve `ExceptionCode=10` a los ~6 s.
- Leer `THREAD guard`/`guard-exit` y `mem: misaligned section`.
- Si el run pasa de 6 s y llega al PVR, revisar el `alloc-fail` de
  72 B con `PS4PAGE`/`mem-map`/marcas PVR/EPG.

## [0.1.1as] — 2026-11-17 — 🧪 heap chunks, páginas y registros

### Diagnóstico

El `alloc-fail` de 72 B con `flex=66 MB` del run `ar` no es un
desbordamiento: los canarios `PS4HRESE`/`PS4STACK`/`PS4MSECT`/
`PS4TEXCN`/`PS4XBTCN` están intactos. La reserva de heap era un solo
`malloc(32 MB)`, que musl sirve por `mmap`; liberarla no devuelve
huecos al heap pequeño de `sbrk`. La ruta del fallo es
`CPVRChannelGroups::UpdateFromClients` (`0xdd15c0`) /
`CPVRChannelGroups::Update` (`0xdd02d0`) / `CPVREpgContainer`
(`0xd6e6f0`).

### Changes

- **Heap reserve chunks:** 512 × 64 KiB (`HEAP_RESERVE_CHUNK`), allocated
  consecutively before PVR/Home and freed in reverse order; each chunk
  carries `PS4HRESE` and the release logs `release-heap-corrupt` if any
  canary changed. 64 KiB is below musl's mmap threshold and a multiple
  of 2/4/8/16.
- **`PS4PAGE`:** `mem.log` now logs `sceKernelVirtualQuery` for
  stack/heap/data with `start/end/off`, `flex/direct/stack/pooled/
  committed` and `name`.
- **`alloc-fail`:** logs `rsp`, `rbp` and `caller` in addition to size/
  flex/direct/rss.
- **PVR/EPG markers:** `pvr-groups-before/after` and
  `epg-db-before/after`.
- **`mem-map` enabled** on the console (512 probes).
- **2-byte rule:** `memalloc` enforces a minimum alignment of 2 B and
  even section sizes; texture/FBO and XBT allocations add parity padding
  after the 8 B canary. The NV12/RG8 translators use 2 B/texel.

### Package

SHA-256
`b0f9fe266418cff726b664d2d282ebbc016ca52cd9d641ae444786d25dac8e96`,
592.969.728 B; `PkgTool.Core pkg_validate` OK. Uploaded as
`kodi-ps4-diag-new.pkg`, verified by full download, renamed to
`kodi-ps4-diag.pkg`; only package in `/user/data/pkg`. The previous
`ar` package was removed from the console and archived in `dist/`.
Console test pending.

### Open

- Confirm `PS4PAGE` lines, `mem-map` callers and `rsp/rbp` in
  `crash.log`.
- The 72 B `alloc-fail` should disappear; if not, the live map will name
  the PVR/EPG holder.
- Keep `release-heap-corrupt` absent; if it appears, the chunk canary
  caught an overwrite.

## [0.1.1ar] — 2026-11-17 — 🧪 shared CA store

### Root cause (REA)

The `aq` run 12:51 still dropped `flex` from 197 MB to 1 MB while opening
`<live-url>`, before TLS (`PS4TLS phase=ctx` absent).
The URL is small (79,294 B, HTTP/2 200 from the host). The CA bundle
(118 certs) was passed to libcurl per easy handle
(`CURLOPT_CAINFO`/`CAINFO_BLOB`), so every connection parsed it before
`PS4TlsCtxCallback`. `CCurlFile::CReadState::WriteCallback`
(`0x1127500`) also keeps an unbounded `m_overflowBuffer`
(`realloc` at `0x1127627`; source TODO).

### Changes

- `PS4SharedCaStore()` builds one `X509_STORE` from
  `cachedCaCertsBlob` (PEM read once) and `PS4TlsCtxCallback` installs
  it in each `SSL_CTX` with `SSL_CTX_set_cert_store`.
- On PS4, `SetCommonOptions` no longer sets `CURLOPT_CAINFO` or
  `CURLOPT_CAINFO_BLOB` when the shared store exists; fallback remains
  for an empty blob.
- `ca-mode` now logs `shared=%d file_only=%d blob=%zu`.

### Verification

- `PS4SharedCaStore` and `SSL_CTX_set_cert_store` present in
  `build/kodi-ps4/kodi-ps4`; `ca-mode shared=%d...` string in the
  eboot.
- Expected on console: `ca-mode shared=1`, `PS4TLS phase=ctx` and
  `handshake-start`, and no 197 MB→1 MB drop.

### Package

SHA-256
`e9282ecb64790fb3b0843dce955b44d59720618ff927ae84af000fb9ca127d4e`,
592.969.728 B; `PkgTool.Core pkg_validate` OK. Uploaded to
`/user/data/pkg/kodi-ps4-diag-new.pkg`, verified by full download,
renamed to `kodi-ps4-diag.pkg`; only package in `/user/data/pkg`.
Console test 13:17: `ca-mode shared=1`, TLS starts; remaining
`alloc-fail 72` in PVR groups. See
`docs/sessions/2026-11-17-ar-pvr-72b.md`.

### Open

- Test the chunked heap reserve (`0.1.1as`, 512 × 64 KiB, 32/32) and
  read `PS4PAGE`/`mem-map` to confirm whether the 72 B PVR group/EPG
  allocation disappears. If it persists, test 48 MB heap + 16 MB kernel
  and/or the dedicated PVR loader.
- Moving M3U/EPG to a dedicated loader and not updating groups until
  `CONNECTED` is the structural follow-up.
- Firewall: allow PS4 outbound 443/53 and prefer IPv4 only as an A/B;
  TLS already starts, so it is not the 72 B local failure.
- If TLS still stalls after the memory fix, test HTTP/1.1/TLS1.2 and a
  local M3U.

## [0.1.1aq] — 2026-11-17 — 🧪 M3U/EPG read-error and selection boxes

### Root cause (REA)

`pvr.iptvsimple.so` SHA-256
`279d1e140795dc17a7dffdb43c90986183cb78a01ab3961c36d39a5d75740205`.
`iptvsimple::utilities::FileUtils::GetFileContents` (`0x209390`) used
`while (int bytesRead = file.Read(...))` and appended even when `Read`
returned `-1`. The failed `<live-url>` download turned
`append(buffer, -1)` into a near-`SIZE_MAX` allocation: `flex` fell from
197 MB to 1 MB (`curl-fill-fail`), every XBT skin texture failed
(`lists/focus.png`, `lists/panel.png`, sidebar icons) and the PVR/curl
thread took `SIGSEGV` (`rip=0x0`, `cr2=0x4`). `ReadFileContents`
(`0x209fd0`) already checked `<1`; the bug was only in `GetFileContents`.

### Changes

- **`pvr.iptvsimple` patch**
  `port/addons/pvr.iptvsimple/0001-fileutils-read-error.patch`:
  `Read() > 0` loop, 64 MB cap in `GetFileContents`/`ReadFileContents`,
  and `scripts/build-pvr-iptvsimple.sh` applies it after checkout.
- **`TextureBundleXBT`:** `PS4TextureLoadAllowed(packedSize)` caches the
  flexible reading for 50 ms, still loads small textures (`<= 64 KB`,
  focus/selection boxes) at low memory, defers only large bundles, and
  catches `std::bad_alloc` (`PS4 texture-defer name=... packed=...`).
  Thresholds override with `PS4_TEXTURE_DEFER_MB`/`KB` or
  `/data/kodi-ps4/texture-defer-{mb,kb}`.
- **Console:** removed `/data/kodi-ps4/ca-file` to use the CA blob
  default.

### Package

SHA-256
`80884d5e9de941ac3453df179028af748e1b3bf2d60c9d9879377a85b581f0a3`,
592.969.728 B; `PkgTool.Core pkg_validate` OK. Uploaded to
`/user/data/pkg/kodi-ps4-diag-new.pkg`, verified by full download
(same SHA and size), renamed to `kodi-ps4-diag.pkg`; only package in
`/user/data/pkg`. Console test pending.

### Open

- Test the same M3U/EPG workload: a failing M3U must not move `flex` to
  1 MB or crash; the selection boxes/icons must load; `texture-defer`
  should mention only large textures.
- If the M3U/EPG exceeds 64 MB, it now fails explicitly instead of
  exhausting the console; stream/parse it in a later round.

## [0.1.1ap] — 2026-11-17 — 🧪 canarios de desbordamiento

### Changes

- **Kernel reserve canary:** `PS4MemoryReserveInit` writes `PS4KRESE`
  at both ends of the `sceKernelMapFlexibleMemory` block;
  `PS4MemoryReserveRelease` checks it before `sceKernelMunmap` and logs
  `release` or `release-corrupt`.
- **`memalloc` section canary:** each section reserves eight extra bytes
  and stores the requested size; `memalloc_free`/`memalloc_destroy`
  check `PS4MSECT` at `offset + requested`. This detects a texture/VBO
  writing into the next section.
- **Texture/FBO canary:** `glTexImage2D` and `fbo_make_color_texture`
  allocate `bytes + 8`, write `PS4TEXCN` at `pixels + bytes`, and
  `glTexSubImage2D`/replace/delete check it. The FBO path covers the
  GPU color surface.
- **XBT canary:** `ConvertFrameToTexture` allocates
  `PackedSize/UnpackedSize + 8`, writes `PS4XBTCN`, and checks after
  `CXBTFReader::Load` and `lzo1x_decompress_safe`.
- **Stack canary logger:** the shim is built with
  `-fstack-protector-all`; `--wrap=__stack_chk_fail` routes hits to
  `__wrap___stack_chk_fail`, which writes `PS4STACK canary-fail` to
  `crash.log` before aborting. `PS4_STACK_CANARY` is OFF in release.
- `pthread_attr_setguardsize`/`pthread_getattr_np` are not implemented
  in the Orbis libc (empty archive members), so thread stacks cannot be
  guarded through pthread attributes; documented limitation.

### Verification (REA/objdump)

- `PS4MemoryReserveInit` `0x1786fd`: `movabs $0x455345524b345350`
  (`PS4KRESE`); `shl $0x13` at `0x1785c2` still gives 32 MB heap.
- `PS4MemoryReserveRelease` `0x178921`/`0x178937`: start/end compare and
  `release-corrupt`.
- `memalloc_free` `0x51af9`: `movabs $0x544345534d345350` (`PS4MSECT`)
  and `printf`; `0x51caf` calls `__wrap___stack_chk_fail`.
- `glTexImage2D` `0x437a5`: `PS4TEXCN`; `glTexSubImage2D` `0x4477e`
  calls `texture_canary_check`.
- `ConvertFrameToTexture` `0x9ee2d2`/`0x9ee39e`: `add $0x8` to the
  vector size; `0x9ee31b`/`0x9ee4dd` `PS4XBTCN`; checks at `0x9ee365`
  and `0x9ee563`.
- `__wrap___stack_chk_fail` at `0x177c80`; `PS4STACK canary-fail`
  present in the eboot.

### Package

SHA-256
`5e801ac49e5504ad1a257fcfb6f6490698cc2617d4c8c0292dfc9e5ca9f07da8`,
592.969.728 B, `PkgTool.Core pkg_validate` OK. Uploaded to
`/user/data/pkg/kodi-ps4-diag-new.pkg`, verified by full download
(same SHA and size), then renamed to `kodi-ps4-diag.pkg`; it is the
only package in `/user/data/pkg`. Console test pending.

### Open

- Install `kodi-ps4-diag.pkg` and run with `mem-canary`/`thread-canary`;
  add `mem-map` for one run if the canaries stay silent.
- If a canary fires, use the logged section/texture/XBT name to fix the
  producer; do not increase the reserves again without that evidence.

## [0.1.1ao] — 2026-11-17 — 🧪 single diagnostic package (32/32 + texture-defer)

### Changes

- **Heap reserve 32/32:** `PS4AllocTrace.cpp` splits the 64 MB default
  budget as `bytes / 2` instead of `bytes / 4` (16 MB heap + 48 MB
  kernel). `operator new` still releases the malloc'd part first and the
  `PS4HRESE` canary distinguishes `release-heap` from
  `release-heap-corrupt`. `0.1.1an` exhausted the 16 MB heap during the
  Home/PVR texture load.
- **`texture-defer`:** `CTextureBundleXBT::ConvertFrameToTexture`
  checks the flexible pool through a 500 ms cache; with
  `0 < flex < 64 MB` it returns an empty texture before allocating the
  frame buffer and logs `PS4 texture-defer flex=... MB below 64 MB`
  (5 s rate limit). This turns the 9,025 B `alloc-fail` into a missing
  image instead of a fatal `bad_alloc`. Temporary diagnostic guard, not
  the final behaviour.
- **`mem-map` 512 probes:** the pending `MAX_PROBES=512` change is now
  captured in `port/diag/overlay`.
- **TLS boundary:** the `SSL_CTX` callback stores the socket in a
  `thread_local` and `PS4TlsMsgCallback` logs `TCP_INFO` on inbound
  `ServerHello` (type 2) and `Finished` (type 20) using `SSL_get_fd`
  with the thread-local fallback. Line format:
  `PS4TLS tcp ... phase=serverhello|finished ... snd_mss/rtt/retrans/
  segs_out/bytes_retrans`.

### Verification (REA, real artifact)

`build/kodi-ps4/kodi-ps4` SHA-256
`55cefc6df43f5bc1d8f590656d7c37721b58f12db2f78ea89a28c881dade95ae`:

- `PS4MemoryReserveInit` `0x176277`: `shl $0x13` (64 * 2^19 = 32 MB)
  and `PS4HRESE` at both ends of the block (`0x176299`/`0x1762a6`).
- `ConvertFrameToTexture` `0x9ebb36`: `add $0xfffffffffc000000` +
  `cmp`/`setb` implements `flex == 0 || flex >= 64 MB`; the `je` at
  `0x9ebbe5` returns the empty texture before `GetPackedSize()`.
- `PS4TlsMsgCallback` `0x11346a5`: `SSL_get_fd`, `%fs` thread-local
  fallback, `getsockopt` TCP_MAXSEG/TCP_INFO and the type 2/20 checks.

### Package

SHA-256 `f5b39bc3a5fe7eeaf0c9aa47e624f90bfb0aa992b21719339bdd2353a7d3c1ea`,
592.969.728 B, `PkgTool.Core pkg_validate` OK. Uploaded to
`/user/data/pkg/kodi-ps4-diag-new.pkg`, verified by full download
(same SHA and size), then renamed to `kodi-ps4-diag.pkg`; it is the
only package in `/user/data/pkg`. Console installation/test pending.

### Open

- Install `kodi-ps4-diag.pkg` and test with the 395-channel workload.
- Expected: `init-heap` 32 MB, `Home.xml` passes, `texture-defer` instead
  of `alloc-fail 9025`, `phase=serverhello` with `rtt/retrans` before the
  ~5 s gap.
- If Home/PVR still drains the pool, reduce the peak (`LoadPlayList`/
  `Epg::Init`) instead of increasing the reserve again.

## [0.1.1an] — 2026-11-16 — 🧪 single diagnostic package (dual reserve)

### Changes

- **Dual emergency reserve:** the 64 MB budget is split into 16 MB
  `malloc` heap + 48 MB kernel flexible mapping. `operator new` tries
  `PS4HeapReserveRelease()` first (returns the block to libc malloc),
  then the kernel reserve (only useful for `pthread_create`/`mmap`).
  Fixes the 21:11/21:42 `bad_alloc` where `malloc(32/72)` failed while
  `flex=49-66 MB` free: `sceKernelMunmap` does not add free chunks to
  the libc heap.
- **Crash handler registers:** logs `crash-regs signal=... code=...
  addr=... rip=... rsp=... rbp=... rax=... cr2=...`, because
  `backtrace()` from the signal handler only returned its own frames.
- Keeps lazy `CAddonRepos`, TLS trace, `IsGUIThread` guard and all
  `am`/`al`/`ak` fixes.

### Verification (static)

- Strings in `build/kodi-ps4/kodi-ps4` and
  `build/kodi-core-eboot.bin`: `init-heap`, `release-heap`,
  `init-heap-failed`, `crash-regs signal=...`.
- `PS4HeapReserveRelease()` `0x176490`,
  `PS4MemoryReserveRelease()` `0x176550`,
  `__wrap_pthread_create` `0x1750e0`.

### Package

SHA-256
`a4f424ce17b703ba15388a6e92f204ce6f6d25d0aa55f714c7975ad03890b88a`,
592.969.728 B. Uploaded as `kodi-ps4-diag-new.pkg`, verified by full
download (same SHA), then renamed to `/data/pkg/kodi-ps4-diag.pkg`; it
is the only package in `/data/pkg`.

### Test 22:06 (`an`)

- `memory-reserve.log`: `init-heap`, `init`, `release-heap`,
  `release`; no `release-heap-corrupt`.
- `an` passed `Home.xml` (the 72 B `CGUIAction` failure of `am` is
  gone) and reached `app-init-end` with `flex=56 MB`.
- Next failure: `alloc-fail size=9025 flex=40960KB` in
  `CTextureBundleXBT::ConvertFrameToTexture` (Home/PVR texture), not a
  reserve overflow.
- Coredump rescatado en
  `build/logs-2026-11-16-an-final/coredump-1794877576/`
  (`FGNM00012_1794877576.sorbisdmp`, `report.log` con `reason=0x1`).
- TLS: `phase=ctx` +172 ms, ClientHello 512 B, no ServerHello before
  the crash; the ~5 s is still after ClientHello (network/stack PS4).

### Pending (completed in `0.1.1ao`)

- Increase the heap share to **32 MB heap + 32 MB kernel** (or 24/40)
  and keep the `PS4HRESE` canary.
- Add a texture guard in `CTextureBundleXBT::ConvertFrameToTexture`/
  `CGUITextureManager::Load` when `flex < 64 MB` (`texture-defer`),
  so a 9 KB texture cannot kill the main thread.
- `mem-map` with 512 probes to measure the real heap live bytes.
- Re-test TLS once the app survives Home; add `TCP_INFO` at
  `ServerHello`/`Finished` and A/B `net-tls12`.

All four items are implemented in `0.1.1ao`; console validation is still
pending (see the section above).

## [0.1.1am] — 2026-11-16 — 🧪 single diagnostic package (lazy catalog)

### Changes

- **Lazy `CAddonRepos`:** `CAddonInstallJob::Install` used to build the
  full repository catalog (`843+` addons, JSON, `CAddonInfo`) for every
  install, even when all dependencies were already present. It only
  needs the catalog for `FindDependency`; now a
  `std::unique_ptr<CAddonRepos>` is created on first use and logs
  `PS4 addon install: building CAddonRepos lazily for dependency ...`.
  This removes the 88 B `alloc-fail` peak in the normal install path.
- **TLS handshake boundary:** `SSL_CB_HANDSHAKE_DONE` logs version,
  group, cipher, session reuse and verify result; `TCP_INFO` at
  `phase=ctx` logs MSS/RTT/retrans/segments so a 5 s gap can be
  classified as pre-handshake, retransmission or verification.
- Keeps all `al`/`ak`/`aj` fixes.

### Verification (static)

- Strings in `build/kodi-ps4/kodi-ps4` and
  `build/kodi-core-eboot.bin`: `PS4TLS phase=handshake-done`,
  `PS4TLS tcp`, `PS4 addon install: building CAddonRepos lazily for
  dependency`, `playback-release-skip-non-gui`.
- `__wrap_pthread_create` `0x1750e0`, `IsGUIThread` `0x920d00`.

### Package

SHA-256
`1ba52475777db94fada1cbfa0230c44671a8271446237c1efa16f1b7c92c262a`,
592.969.728 B. The first upload to `/data/pkg/kodi-ps4-diag.pkg` failed
because the console went offline; the remote was re-checked and was still
the verified `al`. `am` was uploaded as `kodi-ps4-diag-new.pkg`, its SHA
was verified by full download, and it was renamed to
`/data/pkg/kodi-ps4-diag.pkg`. It is the only package in `/data/pkg`.

### Pending

- Install with `tls-trace`, load the 395 channels, open an HLS channel
  and install `inputstreamhelper`/`logviewer`.
- **20:57 run:** `SIGSEGV` in the `script.logviewer` CPython thread,
  `flex=117 MB`, no coredump. `httpserver.py` called
  `log_location()`/`xbmc.executeJSONRPC` at import; a backup
  (`httpserver.py.orig`) and a lazy `log_path` patch were uploaded.
- **21:08 run:** the logviewer crash repeats with `flex=39–48 MB`
  after the PVR/EPG data (~104 MB); the handler writes the signal
  header without a backtrace. `PS4RESERVE release flex=105472KB`
  confirms the kernel reserve works. A second add-on patch defers
  `http.server`/`_ssl` import (`service.py.orig` backup).
- **TLS evidence (21:08):** `phase=ctx` 156 ms after the curves
  option, ClientHello 512 B (X25519), no ServerHello before the crash.
  The ~5 s is after ClientHello (network/retransmission/PS4 stack),
  not the CA store; `setsockopt(TCP_MAXSEG,1400)` fails `errno=22`.
- **21:42 run with `/data/kodi-ps4/ca-file`:** `file_only=1`, no CA
  blob drop/error 77. The crash moves to `alloc-fail size=72` in
  `Home.xml` (`CGUIControlFactory::Create → CGUIListItemLayout →
  CGUIAction`), with `PS4RESERVE release flex=66560KB` after the kernel
  reserve; `malloc(72)` still fails. The logviewer v2 patch prevented
  the CPython SIGSEGV; the remaining killer is the libc heap.
- **REA:** `operator new` `0x1763d0`/`0x100450` proves the kernel reserve
  only does `sceKernelMunmap`; `Curl_ssl_setup_x509_store` shows the
  per-easy-handle `PEM_X509_INFO_read_bio`/`X509_STORE_add_cert` blob
  parse. See `docs/sessions/2026-11-16-rea-desborde-memoria.md`.
- **Next (`0.1.1ao`, done):** heap-reserve canary (`PS4HRESE` +
  `release-heap-corrupt`), `mem-map` 512 probes to stop the `full=69k`
  undercount, and PVR/Home phase attribution. Built on 2026-11-17.
- Check `building CAddonRepos lazily` does not appear for installs whose
  dependencies are already present, and that the 64 MB guard is not hit.
- Check `playback-release-skip-non-gui` appears instead of a GUI
  deadlock during add-on install.

## [0.1.1al] — 2026-11-16 — 🧪 single diagnostic package (TLS trace + hangs)

### Changes

- **TLS trace:** with `/data/kodi-ps4/tls-trace` (or `PS4_TLS_TRACE=1`),
  `CCurlFile` installs a `CURLOPT_SSL_CTX_FUNCTION` callback and an OpenSSL
  message callback. It logs `PS4TLS phase=ctx`, every handshake/alert
  message with a monotonic timestamp, the result of
  `CURLOPT_SSL_EC_CURVES`, and `tlsgroup`/`tlscipher`/`tlsreused`/
  `tlsverify` in the `PS4NET` post line. Application data is not logged.
- **GUI-thread safety:** new `CApplicationMessenger::IsGUIThread()`.
  `PS4MemoryReleaseForPlayback()` only frees Home/textures on the GUI
  thread; from a worker it logs `playback-release-skip-non-gui` and
  returns. This removes the `CAddonInstallJob::DoWork` →
  `FreeResources`/`FreeUnusedTextures` deadlock risk.
- **Allocator evidence:** `PS4AllocFailureWrite` also calls
  `PS4MemMapSnapshot("alloc-fail")`, so `mem-map.log` records live bytes,
  allocations, delta and the top callers at the failure.
- Keeps `ak`'s kernel flexible reserve + `pthread_create` retry, `aj`'s
  pre-playback release/crash-handler guard and `ah`/`ag` fixes.

### Verification (static)

- Strings in `build/kodi-ps4/kodi-ps4` and `build/kodi-core-eboot.bin`:
  `PS4TLS phase=ctx`, `PS4TLS msg`, `PS4TLS curves option result`,
  `playback-release-skip-non-gui`.
- `__wrap_pthread_create` `0x1750e0`,
  `PS4MemoryReleaseForPlayback()` `0x1771e0`,
  `CApplicationMessenger::IsGUIThread()` `0x920d00`.

### Package

SHA-256
`cfcb6db31e9cf923091fc0993dc4ca8821e1ae5da43b9033b7f4b6fccdeff00d`,
592.969.728 B. Uploaded as `/data/pkg/kodi-ps4-diag.pkg`; remote SHA
verified by full download. Only package in `/data/pkg`.

### Pending

- Install, enable `tls-trace` (already created on the console), load the
  395 channels and open an HLS channel. Analyze `PS4TLS` timestamps to
  locate the ~5 s (pre-ClientHello, ClientHello→ServerHello, or
  ServerHello→Finished).
- Confirm `playback-release-skip-non-gui` during add-on install instead
  of a GUI deadlock.
- If the trace points to FFmpeg, add the same callbacks to
  `libavformat/tls_openssl.c` in the next diagnostic.

## [0.1.1ak] — 2026-11-16 — 🧪 single diagnostic package (PVR thread)

### Changes

- **Kernel flexible reserve:** the 64 MB emergency reserve is now created
  with `sceKernelMapFlexibleMemory(&p, 64 MiB, PROT_CPU_READ|CPU_WRITE, 0)`
  and released with `sceKernelMunmap(p, 64 MiB)`, instead of `malloc`/`free`.
  Releasing it returns pages to the flexible pool that `mmap`/thread stacks
  actually consume.
- **`pthread_create` retry:** `__wrap_pthread_create` captures
  `EAGAIN`/`ENOMEM`, calls `PS4MemoryReserveRelease()` and retries once. If
  the retry also fails, it frees the canary context, decrements the thread
  count and returns the error.
- Keeps all `aj` changes (pre-playback Home/PVR release, `PS4CrashHandler`
  `siginfo` validation, addon-install release-first guard, `ah` reserve,
  `ag` 4→2 guards, CA blob-only, 64 KiB net pool, sharded map).

### Root cause (Ghidra/Rizin)

`FGNM00012_1794850956`: `flex` fell to 0 after PVR creation (~176 MB);
`IptvSimple::ConnectionEstablished` (`0x56d30`, Ghidra `0x156d30`) called
`pthread_create` (`0x56e14`), got `EAGAIN/ENOMEM`, threw
`std::system_error` (`0x56e55`) and terminated. `ConnectionManager::Start`
(`0xd9530`) has the same pattern. `thread.log` shows the attempt
`id=17` at the crash second and no `THREAD exit`. Full analysis:
`docs/sessions/2026-11-16-crash-34878-pvr-thread.md`.

### Verification (static)

- `__wrap_pthread_create` `0x1750e0`:
  `call pthread_create@plt` `0x1751e6`,
  `call PS4MemoryReserveRelease()` `0x1751f9`,
  retry `pthread_create@plt` `0x175221`.
- Imports `sceKernelMapFlexibleMemory` and `sceKernelMunmap` in the ELF.
- String `THREAD retry after reserve release result=%d` present in
  `build/kodi-ps4/kodi-ps4` and `build/kodi-core-eboot.bin`.

### Package

SHA-256
`75810d95177ed757e4298253475930b5273bb62893745e92d42fd3d2b2737ce0`,
592.969.728 B. Uploaded as `/data/pkg/kodi-ps4-diag.pkg` and verified by
a full remote download (same SHA); it is the only package in `/data/pkg`.

### Pending

- Console test with 395 channels and `inputstreamhelper`/`logviewer`:
  `memory-reserve.log` must show `release` raising `flex`, with no
  `pthread_create`/`std::system_error`/CE-34878.
- If the retry is insufficient, catch `std::system_error` in
  `pvr.iptvsimple` and degrade the connection state.
- Full addon support (lazy catalog, CPython budget, remove the 64 MB
  guard) remains open: `docs/ADDONS-SUPPORT.md`.

## [0.1.1aj] — 2026-11-16 — 🧪 single diagnostic package (addon safety)

### Changes

- **Pre-playback release:** before opening a video, if `flex < 192 MB`,
  clean unused images/textures and call `CGUIWindow::FreeResources(true)`
  on Home (including the PVR widget/list-provider data). The H.264 decoder
  then has room for its frame buffers.
- **Crash handler validation:** `PS4CrashHandler` now checks that `siginfo`
  is a plausible aligned pointer before reading `si_addr`. The
  `FGNM00012_1794849239` crash delivered `rsi=1`, which made the handler
  fault again at `0x19` and lose the original stack.
- **Addon install safety:** before `CAddonInstallJob::DoWork`, if
  `flex < 192 MB`, release Home/PVR/textures; if `flex` is still
  `<64 MB`, abort the install with a clear error instead of hitting
  `bad_alloc`/null deref in `CAddonRepos`/JSON/CPython.
- **Product goal:** full support for Kodi extensions is now recorded in
  `AGENTS.md` and `docs/ADDONS-SUPPORT.md`. The 64 MB addon guard is a
  temporary diagnostic safety net, **not** the final behaviour; the target
  is lazy `CAddonRepos`/`CAddonInfo`, cache release and a CPython budget.
- Keeps `ah`'s reserve/image guard and `ag`'s 4→2 guards, CA blob-only,
  64 KiB net pool, sharded map and quiet SQLite VFS.

### Verification

- `PS4CrashHandler` `0x175810`: `cmp $0x10001,%rsi` / `test $0x7,%sil`;
  only loads `0x18(%rsi)` when the pointer is plausible.
- `CAddonInstallJob::DoWork` `0xb1e190`: calls
  `GetAvailableFlexibleMemorySize` and `PS4MemoryReleaseForPlayback`
  (`0xb1e1a7`/`0xb1e1b4`), then compares with `0x3fffffe` (64 MB).
- `PS4MemoryReleaseForPlayback` `0x177120`; the strings
  `PS4 playback: flex=...` and
  `PS4 addon install: flex=... below 64 MB after releasing caches` are in
  the ELF and in `build/core-stage/eboot.bin`.

### Package

SHA-256
`a48f2faa98d766ed500f075a2caf22c537f668ed37eb5bb3466b7b0c9cb57fd2`,
592.969.728 bytes. The first upload attempt failed because the console
went offline. After FTP came back, the remote file was downloaded and
verified as the last valid `ah` (SHA `40d76a47…`, 592.969.728 B), not a
partial `aj`. The second upload of `aj` succeeded and the remote size is
592.969.728 B; a full remote download is being hashed to confirm
`a48f2faa…` before treating it as active. `0.1.1ai` was built but folded
into `aj` and never uploaded separately.

### Remaining

- **Full addon support:** install `script.module.inputstreamhelper`,
  `script.logviewer`, a `plugin.video.*` and `inputstream.adaptive` with
  the 395-channel workload; make the catalog lazy and release
  `CAddonRepos`/`CAddonInfo` so the 64 MB guard can be removed.
- Validate `aj` on console: video decode without `h264_slice_init` OOM,
  addon install with memory release, and a real stack in `crash.log` if a
  new SIGSEGV occurs.
- TLS still needs connection/session reuse and FFmpeg TLS instrumentation.

## [0.1.1ah] — 2026-11-16 — 🧪 single diagnostic package (initial crash)

### Changes

- **Emergency flexible reserve:** `CApplication::Initialize()` reserves
  64 MB (touched pages) before PVR/Home. Normal and aligned `operator new`
  release it and retry the same allocation when it fails, but only for
  requests up to 4 MB (a speculative huge allocation must not consume the
  reserve). Configurable with `PS4_MEMORY_RESERVE_MB` or
  `/data/kodi-ps4/memory-reserve-mb` (16..128 MB).
- **Large-image pressure limit:** `CImageLoader::DoWork()` defers GUI
  image decoding when `flex < 128 MB`, so PVR logos/fanart cannot consume
  the headroom needed by Home controls/animations. Local small textures,
  fonts and the video renderer are untouched.
- Keeps `ag`'s 4→2 guards, CA blob-only path, 64 KiB network pool,
  sharded map, quiet SQLite VFS and `memalloc` alignment fix.
- Diagnostic series is 13 patches (`0001`–`0013`); release `port/` is
  untouched.

### Verification

- Final ELF symbols: `PS4MemoryReserveInit` `0x1760b0`,
  `PS4MemoryReserveRelease` `0x176250`, `operator new` `0x176300`,
  `CImageLoader::DoWork` `0xbd2380`.
- `operator new` disassembly (`0x176300`): after a failed `malloc`, it
  compares the request with `0x400001`, calls
  `PS4MemoryReserveRelease` only for `size <= 4 MB`, retries `malloc`,
  and throws only if the retry fails.
- `CImageLoader::DoWork` (`0xbd2380`): calls
  `GetAvailableFlexibleMemorySize`, defers when `1 <= flex < 128 MB`, and
  logs the warning once.
- The strings `PS4RESERVE`, `/data/kodi-ps4/memory-reserve.log`,
  `memory-reserve-mb` and `PS4 image loader: flex=... below 128 MB` are
  present in both `build/kodi-ps4/kodi-ps4` and the packaged
  `build/core-stage/eboot.bin`.

### Package

SHA-256
`40d76a47f547604391b04b39daacbfe9b1434953f2f331689be60f29d5330d2f`,
592.969.728 bytes. Uploaded over the only console package:
`/data/pkg/kodi-ps4-diag.pkg`; remote size matches. `0.1.1ag` is no longer
on the console; it remains in local `dist/`.

### Test 14:03 (`0.1.1ah`)

- Reserve `init flex=277504KB`, `release flex=66560KB`: the 24/504 B
  `CGUIControlFactory::Create` crash no longer terminates the process.
  The app stayed alive for >3 minutes.
- **The memory ceiling remains.** Home/PVR widgets consumed ~147 MB
  (`ca-mode` 214,016 KB → `app-init-window-after` 66,560 KB), and `flex`
  later reached **0 MB**. A 96 B `alloc-fail` in a weather/settings job
  at 51,200 KB was caught by `CJobManager`.
- The large-image guard fired once (`flex=38 MB`); it cannot reclaim the
  PVR widget data already loaded.
- H.264 1080p playback (yuv420p, 29.97/30 fps) fails with
  `h264_slice_header_init() failedCould not allocate memory`; the decoder
  falls into stillframe. The 4→2/renderer path has no GL/format errors.
- TLS: M3U `tls=5144 ms`, logos ~5.4 s each, HLS `Input #0` 34–36 s
  after 4 new handshakes. FFmpeg has no `PS4NET phase=post` yet.
- Full review: `docs/sessions/2026-11-16-revision-tls-video-ah.md`.

### Test 14:13 (`0.1.1ah`): addon install crash

- `FGNM00012_1794849239`, `reason=0xb`, `ExceptionCode=11`, 622.9 s.
  `script.module.inputstreamhelper` 0.8.6 installed correctly;
  `script.logviewer` 2.1.8 installed and started its Python service.
- Crash at `flex=9,216 KB`; `alloc-fail` of 88 B in
  `CAddonInstallJob::DoWork → CAddonRepos → CAddonDatabase` (JSON/
  `CVariant`) and in `CAddonsDirectory::GetDirectory`.
- The crash handler itself faulted at `PS4CrashHandler+0x11`
  (`mov 0x18(%rsi),%rdx`) with `rsi=1`, so `crash.log` has no original
  stack. The handler must validate `siginfo`.
- Diagnosis: addon browser/repository has 843 entries; install/Python at
  9 MB flexible is not viable. Not an `inputstreamhelper` code bug.
- Full review: `docs/sessions/2026-11-16-crash-addons-inputhelper.md`.

### Remaining

- `0.1.1ai` releases Home/PVR resources before opening video when
  `flex < 192 MB`; pending build/upload/console test.
- TLS still needs connection/session reuse and FFmpeg TLS
  instrumentation; the 2.4 GHz link is not the cause.

## [0.1.1ag] — 2026-11-16 — 🧪 single diagnostic package (4→2 guards)

### Changes

- **`glTexSubImage2D`:** the destination row uses `t->bpp` bytes per
  texel, but the generic `upload_row` paths write 4 B for
  `RGBA/RGB/ALPHA`. The call is now rejected with
  `GL_INVALID_OPERATION` unless the creation format matches:
  - `t->bpp == 1`: `GL_LUMINANCE` + `GL_UNSIGNED_BYTE`;
  - `t->bpp == 2`: `GL_LUMINANCE_ALPHA` + `GL_UNSIGNED_BYTE`, or
    `GL_RED` + `GL_UNSIGNED_SHORT`;
  - `t->bpp == 4`: the 4-byte formats accepted by `upload_row`.
  A positive `unpack_row_length` shorter than `width` is rejected with
  `GL_INVALID_VALUE` (the source row would be read short).
- **`glTexImage2D`:** same `unpack_row_length >= width` guard; width and
  height remain capped at 4096.
- Keeps the `0.1.1af` CA blob-only path, the 64 KiB network pool, the
  sharded allocation map, the quieter SQLite VFS and the `memalloc`
  alignment fix.
- Diagnostic series is 13 patches (`0001`–`0012` + `0013`); the old
  `0014` was folded into `0013`. Release `port/` is untouched.

### Verification

- `glshim.o` (Rizin): `glTexSubImage2D` `0x080040c0`; the row-length
  check and the bpp/format branches are present. `upload_row` fast path
  `0x08003570` copies exactly `width * 2` bytes for RG8.
- Final `build/kodi-ps4/kodi-ps4` (objdump): `glTexSubImage2D`
  `0x43d40`, row-length guard `0x43e09`, bpp/format branches
  `0x43e43`–`0x43e9f`; `glTexImage2D` `0x42bb0`, row-length guard
  `0x42c7d`; `upload_row` `0x431f0`.
- Packaged `build/core-stage/eboot.bin` (raw): `glTexSubImage2D`
  `0x65240`, row-length guard `0x65309`, bpp/format branches
  `0x65343`–`0x653aa`; `glTexImage2D` `0x640b0`, row-length guard
  `0x6417d`. The guards are in the binary inside the PKG, not only in the
  build-tree ELF.
- Rizin reads the 115 MB final ELF with a provider `SIGSEGV`; the
  object-level Rizin evidence plus final-binary `objdump` are the
  recorded verification. The ELF is unchanged (`artifact_changed=false`).

### Package

SHA-256
`bcca423d47413ed08ec69507bde13813ad2f5e2421d7c7ba9e14db9426a47558`,
592.969.728 bytes. Uploaded over the only console package:
`/data/pkg/kodi-ps4-diag.pkg`; remote size matches. `0.1.1af` is no
longer on the console; it remains in local `dist/` as history. Superseded
by `0.1.1ah`; the 4→2 guards remain.

### Remaining

- The `0.1.1af` crash is **not** fixed by `ag`: `PVR create` + Home
  consume the flexible pool (197 → 66 MB) and a 24/504 B `new` fails in
  `CGUIControlFactory::Create`. The guards are for direct/GPU memory.
- Kernel/memory model (flexible 512 MB preallocated vs direct ~4.5 GB,
  no conversion, no OOM killer): `docs/sessions/2026-11-16-kernel-ps4-memoria.md`.
- TLS `PS4NET phase=pre/post` still needs a lighter Home/395-channel
  workload; the app crashes before TLS.

## [0.1.1af] — 2026-11-16 — 🧪 single diagnostic package

### Changes

- **CA:** on Orbis, use the preloaded `cachedCaCertsBlob` (200,116 B)
  instead of setting `CURLOPT_CAINFO` on every easy handle. The file is
  only used when `/data/kodi-ps4/ca-file` is present or the blob is
  empty. This targets the `error 77 / error adding trust anchors` seen
  under 25 concurrent sessions.
- **Network pool:** `sceNetPoolCreate("kodiNetPool", 64 * 1024, 0)`
  instead of 4 KiB. Generic; to be measured with `PS4NET`.
- Includes the `0.1.1ae` 64 KiB `memalloc` fix, sharded map and quieter
  SQLite VFS.
- Diagnostic series is now 14 patches (`0013` + `0014`).

### Package

SHA-256
`d54cabce894eb487624b8827b7bcc60b0e10f14228d62e6c6c4d469789ea044f`,
592.969.728 bytes. Uploaded as the **only** console package:
`/data/pkg/kodi-ps4-diag.pkg`. `0.1.1ae`, `0.1.2` and `0.1.1r` were
removed from `/data/pkg`; `0.1.2`/`0.1.1r` remain in local `dist/` as
archived releases.

### Remaining

- **Session 12:58 (`0.1.1af`)**: `FGNM00012_1794844693`, `reason=0xb`,
  `ExceptionCode=11`, 5.2 s. CA blob works (`file_only=0`, no error 77),
  but `Home.xml → CGUIControlFactory::Create` consumes 197 → 66 MB and a
  24/504 B allocation fails; 14 threads. The 395-channel/logo workload
  still hits the flexible ceiling (`PVR create` ~105–170 MB). The single
  package does not hardcode a limit; use lighter data or add tuning.
- **4→2 bytes review (Rizin/Ghidra)**: `upload_row` fast path is safe;
  `glTexSubImage2D` lacked a `format/type` vs `t->bpp` check and
  `unpack_row_length >= width`; a mismatched call could write 4 B into a
  1/2 B row. Implemented and verified in `0.1.1ag`.
- TLS canary will log `PS4NET phase=pre/post` once the memory peak is
  avoided; the crash happens before TLS.

## [0.1.1ae] — 2026-11-16 — 🧪 diagnostic (gmem alignment fix)

### Cause

The `0.1.1ac` session with the 395-channel/logo test data reached
`gmem_used=389 MB` in 7 direct-memory blocks while `tex` was only
21 MB, and `flex` fell to 24 MB. The common 64 KiB section alignment
added in `0.1.1ab` charged 64 KiB to every small vertex/shader/buffer
section. PVR create also consumed 170 MB of flexible memory
(236 -> 66 MB), so memory pressure and the logo storm overlapped.

### Fix

- `takevmem`: small allocations keep their requested alignment;
  64 KiB is used only when `size >= 64 KiB` or `alignment >= 64 KiB`.
- `memalloc_free` still coalesces adjacent free sections.
- `gmem_used/free/total` and `gmem_blocks` remain in the shim `perf`
  line, so the next session can confirm the drop.
- Shim `memalloc.o` SHA-256 `1905dab38cd87448acfe1ee73b0d8625fc9408026fddf86212ae80e92ea0df7c`.

### Package

SHA-256
`e5acf4163682b43fd14be246d61c27f71277521ae311210dffb170f5c40ef2a6`,
592.969.728 bytes, uploaded to
`/data/pkg/kodi-ps4-0.1.1ae.pkg`; remote size matches. `0.1.1ad` was
removed; `0.1.1ae` supersedes it.

### Notes

- The TLS canary is in `CurlFile.cpp` (`PS4NET phase=pre/post`:
  `tlsver`, `conns/REUSED`, `ssl_verify`, MSS/PMTU/retrans/TCP_INFO).
  `0.1.1ae` emits `phase=sock`; `pre/post` need a successful TLS
  handshake.
- Network architecture review and A/B plan:
  `docs/sessions/2026-11-16-red-capa-traduccion.md`.
- **Session 12:38 (`0.1.1ae`)**: first M3U fails with
  `SSL connect error(35) error adding trust anchors from file` while
  `ca-file` forces the file path; the 200.116 B PEM exists in the PKG.
  With 25 concurrent handles `/app0`/PFS reads return error 77. Then
  `alloc-fail size=96 flex=66560KB` and `terminate`; klog
  `ExceptionCode 11`, 12.1 s, coredump `FGNM00012_1794843540`
  preserved in `build/crash-2026-11-16-ae/`. `ca-file` was removed to
  test the preloaded blob. For the 395-channel data use `0.1.1r`.

## [0.1.1ad] — 2026-11-16 — 🧪 diagnostic (threads + SQLite VFS)

### Changes

- `PS4AllocTrace`: 2^19 slots split into **64 shards** of 8,192 entries,
  each with its own lock; `Track`/`Untrack` use at most 64 probes,
  counters are atomic and the snapshot aggregates per shard. This
  removes the global lock contention seen with 23 threads in `0.1.1ab`.
- Header:
  `=== mem-map session pid=… slots=524288 probes=64 shards=64 ===`.
- SQLite VFS (`scripts/setup-m1-deps.sh`):
  - verbose trace is opt-in via `/data/kodi-ps4/sqlite-trace` or
    `PS4_SQLITE_TRACE=1`; the reliable file-size tracking stays on;
  - `ps4_trace_xwrite` no longer calls `sceKernelSync()` per page;
    one flush remains per `xSync()` transaction;
  - `ps4_trace_xread` clamps the head to `amt` and checks `buf`;
  - `ps4_trace_xfilesize` returns the child `rc` before using `*size`;
  - `ps4_size_init_from_path` does not reread the whole DB when the size
    is already tracked;
  - `size-table-full` is logged once; the log rotates per session.
- `libsqlite3.a` rebuilt:
  `dc4b609529abdaaa1adefb72ab99033bf387d1884cd08ef5e6daf3b3cc3527ce`
  (1.348.378 B). `ps4_trace_xwrite` disassembly has no
  `sceKernelSync`; `ps4_trace_verbose` exists.
- `sitecustomize.py` comment corrected: Orbis rejects `TCP_MAXSEG` and
  a pre-connect `getsockopt` can report 536; no code change.

### Package

SHA-256
`b67bf9defdf5d10e025a3b7ea6430782c47be52c5e81098b8c915df897f74225`,
592.969.728 bytes, local `dist/kodi-ps4-0.1.1ad.pkg`.

Uploaded after reopening FTP. However, the `0.1.1ac` session showed
`gmem_used=389 MB/7 blocks` with `tex=21 MB`: the common 64 KiB section
alignment in `memalloc` charged 64 KiB to every small buffer. This is a
regression for the 395-logo workload; `0.1.1ae` keeps the requested
alignment for small sections and is being built to replace `ad`. Do not
use `ad` for the heavy test data; `0.1.1r` is the fallback.

### Validation

Install `0.1.1ad` and test with `mem-map` **off** first (fluidity), then
enable it and confirm Home no longer takes 92 s. `net-canary` is active
for TLS/MSS/DNS A/B; `sqlite-trace` is off. See
`docs/sessions/2026-11-16-fluidez-canarios.md` and
`docs/sessions/2026-11-16-red-capa-traduccion.md`.

## [0.1.1ac] — 2026-11-16 — 🧪 diagnostic (mem-map stall fix)

### Cause

`0.1.1ab` filled the 2^17 live-allocation table during `Home`
(`full=69442`, `untracked=52108`); `Track`/`Untrack` then scanned all
131.072 slots on every allocation/free. `Home` took **91,673 s**
(`window-before` → `window-after`) and the shim measured
`max_frame=100484 ms`; afterwards navigation stayed at 5–6 fps
(`cpu=158–2124 ms/frame`, `proc-cpu=215–420%`). `flex` stayed at
244–262 MB, so this was not an OOM.

### Fix

- `PS4AllocTrace`: 2^19 slots and a hard **64-probe** limit per
  operation; the worst case drops from 131.072 to 64 comparisons.
- `mem-map.log` header includes `slots` and `probes`.
- The `/data/kodi-ps4/mem-map` flag was removed from the console until
  the fixed package is installed, so restarting `0.1.1ab` does not
  reactivate the old map.

### Package

SHA-256
`b5abf6ca3f5a89163a999023d3bfcb89f402329b2e6241acbed2c29fd3bbe2f0`,
592.969.728 bytes, uploaded to `/data/pkg/kodi-ps4-0.1.1ac.pkg`;
remote size matches.

### Next

`0.1.1ad` adds per-thread sharding (64 shards) and the SQLite VFS
optimization (verbose trace opt-in, no `sceKernelSync` per write);
see `docs/sessions/2026-11-16-fluidez-canarios.md`.

## [0.1.1ab] — 2026-11-16 — 🧪 diagnostic (memory audit)

### Contents

- `memalloc_alloc`: block size covers a single request larger than the
  64 MiB default; on `takevmem` failure it unmaps and releases the new
  block instead of leaking it.
- `memalloc_destroy`: `sceKernelMunmap` before
  `sceKernelReleaseDirectMemory`.
- `memalloc_free`: coalesces adjacent free sections; sections use a
  64 KiB common alignment so they can be reused across textures,
  buffers and shaders.
- New `memalloc_used_bytes/free_bytes/total_bytes`; the shim `perf`
  line now prints `gmem_used`, `gmem_free`, `gmem_total` and
  `gmem_blocks`.
- `PS4AllocTrace`: fixed live-allocation map keyed by pointer, with
  caller, size, top callers and delta per phase, in
  `/data/kodi-ps4/mem-map.log` (enabled by `/data/kodi-ps4/mem-map`
  or `PS4_MEM_MAP=1`).
- `PS4MemCanary`: rotates `mem.log` to `mem.old.log` per boot, adds
  `rssmax` from `getrusage` (because `/proc/self/statm` returns 0 on
  Orbis) and marks `brk=n/a` when `sbrk(0)` fails.
- Shim log rotates to `glshim-shim.old.log` per process and includes a
  session header; the 4 MiB cap is effective per file.

### Not included

- SQLite VFS `xread`/`xfilesize` fix (needs a deps rebuild; tracked in
  the memory audit).
- `NetworkFreebsd::queryInterfaceList` and `PreloadCaCertsBlob` (release
  candidates for `0.1.3`).

### Package

SHA-256
`d1196094607280573395f57705fe5d399ffffd4146afff3075dd07e7f0f69534`,
592.969.728 bytes. Uploaded to
`/data/pkg/kodi-ps4-0.1.1ab.pkg`; the remote size matches the local
file. **Retired** from `/data/pkg` on 2026-11-16: its map filled during
Home and stalled the splash for 91.7 s (see `0.1.1ac`).

Diagnostic flags created on the console:

```text
/data/kodi-ps4/mem-canary      mem.log + phase markers
/data/kodi-ps4/mem-map         mem-map.log + top callers
/data/kodi-ps4/alloc-trace     big allocations (>= 16 MB)
/data/kodi-ps4/thread-canary   thread.log
/data/kodi-ps4/crash-handler   crash.log
/data/kodi-ps4/repo-skip       skip repository catalog job
/data/kodi-ps4/ca-file         file-only CA A/B
```

### Validation

Pending on console: launch `0.1.1ab`, reproduce Home with the test data,
then collect `mem.log`, `mem-map.log`, `thread.log`, `crash.log` and
`glshim-shim.log`. The package is **diagnostic**, not release; `0.1.2`
remains the vanilla candidate.

Implementation log:
`docs/sessions/2026-11-16-0.1.1ab-memoria.md`. Audit:
`docs/sessions/2026-11-16-auditoria-memoria-punteros.md`.

## [0.1.1aa] — 2026-11-16 — 🧪 diagnostic (includes WIP 0013)

### Added

- `/data/kodi-ps4/ca-file`: on PS4 use only `CURLOPT_CAINFO` (the bundled
  file), skipping the 118-cert `CURLOPT_CAINFO_BLOB`; A/B for the curl
  `error adding trust anchors from certificate blob: 77`.
- `/data/kodi-ps4/repo-delay` / `/data/kodi-ps4/repo-skip`: delay or
  skip the automatic repository check (default 120 s) to keep it away
  from the Home/PVR startup.
- `pvr-persist-before/after` and `guard-before/after` markers, and
  `t=<epoch>` in `mem.log`/`thread.log`.
- Rebuilt after the host restart wiped `/tmp`: PS4 deps, CPython 3.14.6,
  SWIG 4.5, psbc/OpenGNM and pvr.iptvsimple were restored.

### Open

- `FGNM00012_1794836183` (10:36, `aa`): `ca-file` (`file_only=1`) and
  `repo-skip` were active, but `Home.xml` still consumed **322 → 78 MB**
  and a 48 B `std::string` failed in
  `CGUIControlFactory::GetConditionalVisibility`. The coredump and
  `mem.log`/`thread.log` are in `build/crash-2026-11-16-aa/`; the TLS fix
  could not be validated because the main thread crashed first. The
  395-channel/logos are test data; the vanilla release must not hardcode
  or limit them.

### Not for release

- Includes the `0013` WIP (canaries, probes, guard). The vanilla release
  is the clean series plus only the platform/translator fixes; see
  `docs/sessions/2026-11-16-vanilla-separacion.md`. Do not publish as
  release.

### Package

SHA-256 `c19b0585c7b935e2aa4a91ee710fe6b9ed86cda014a6ded1787285545351f295`,
592.969.728 bytes, uploaded to `/data/pkg/kodi-ps4-0.1.1aa.pkg`.

## [0.1.1z] — 2026-11-15 — 🧪 diagnostic build (not a release)

### Added

- **`mem-canary`**: `/data/kodi-ps4/mem-canary` starts a helper thread that
  appends `flex`, `direct`, `rss`, `sbrk(0)` and `RLIMIT_DATA/AS` to
  `/data/kodi-ps4/mem.log` every second, plus phase markers (`app-init-*`,
  `pvr-create-*`, `pvr-start`, `pvr-manager-start`, `curl-*-fail`,
  `alloc-fail`).  Written with a pre-opened fd so it survives low memory.
- **`thread-canary`**: `/data/kodi-ps4/thread-canary` logs
  `THREAD create/exit id=… stack=… count=…` to
  `/data/kodi-ps4/thread.log` from `__wrap_pthread_create`.
- **`alloc-fail`**: the custom `operator new` now records every failed
  allocation (size/caller/flex/direct/rss) unconditionally; large
  successful allocations still need `alloc-trace`.
- **curl error buffer**: `CURLOPT_ERRORBUFFER` is set in `CReadState` and
  the `Open`/`Stat`/`FillBuffer` failures append the OpenSSL/libcurl
  detail (the previous log only said `SSL connect error(35)`).

### Next diagnostic (captured, build blocked)

- Added but **not built** after the host restart wiped `/tmp`:
  `/data/kodi-ps4/ca-file` (PS4 CA file-only A/B, no blob),
  `/data/kodi-ps4/repo-delay` + `/data/kodi-ps4/repo-skip`
  (repository updater), `pvr-persist-before/after` and `guard-before/after`
  markers, and timestamps in `mem.log`/`thread.log`.
- `/tmp/kodi-deps-ps4`, `/tmp/kodi-ps4/opengnm|freegnm` and the
  pvr.iptvsimple source are gone.  Rebuild with
  `DEPS_PS4=$HOME/kodi-deps-ps4 ./scripts/setup-m1-deps.sh`, **then**
  `DEPS_PS4=$HOME/kodi-deps-ps4 ./scripts/build-python-ps4.sh`
  (`setup-m1-deps.sh` does **not** build CPython; the missing
  `libpython3.14.a` is the `PYTHON enabled but not found` error), then
  `./scripts/setup-psbc.sh`, `./scripts/setup-swig.sh` (host SWIG 4.5,
  also lost with `/tmp`), symlink `/tmp/kodi-deps-ps4`, and
  `build-pvr-iptvsimple.sh` + `package-port.sh`.
  See `docs/sessions/2026-11-16-restauracion-tmp.md`.

### Not for release

- Diagnostic only.  Do not publish; the thread/worker optimization and
  the memory work are still open (`docs/sessions/2026-11-15-hilos-cuelgues.md`).

### Package

SHA-256 `a5411d13e1788fd1427dbf1668b0cf124615188cae85075e2ecbe946bfd7f6b5`,
592.969.728 bytes, uploaded to `/data/pkg/kodi-ps4-0.1.1z.pkg`; the remote
size matches the local package.

## [0.1.1y] — 2026-11-15 — 🧪 diagnostic build (includes WIP 0013)

### Fixed

- **PVR did not start.** The reduced 11-patch series dropped the built-in
  `pvr.iptvsimple` linkage and the `DllAddon::SetBuiltinFunctions()` path.
  `0.1.1x`'s executable had no `ADDON_Create`/`CIptvSimpleAddon` symbols,
  `dlopen()` is a stub on Orbis, and `CPVRManager::Init()` failed with
  `Process: Error processing job` right after `Creating PVR client`.
  `CMakeLists.txt` links `pvr.iptvsimple.a` + `libpugixml.a` with
  `--whole-archive` when `PS4_BUILTIN_PVR=ON`, and `CAddonDll::LoadDll()`
  uses the linked `ADDON_*` entry points for that add-on.

### Evidence

- `nm build/kodi-ps4/kodi-ps4`:
  `ADDON_Create 0x12c4300`, `ADDON_GetTypeVersion 0x12c43b0`,
  `ADDON_GetTypeMinVersion 0x12c4410`; 22 `CIptvSimpleAddon` symbols.
- `ADDON::CAddonDll::LoadDll()` at `0xaea2a0` loads the three entry-point
  addresses directly at `0xaea2f0/0xaea2fb/0xaea306`.
- Package SHA-256
  `d4480249c06c73d8a16526133fbf7b92cf59668efa1c1a2b9ec8c00e11856d83`,
  592.969.728 bytes.

### Changed

- Keeps `0.1.1x`'s screenshot/`glReadPixels` support, PVR planar
  4:2:2/4:4:4 planes, `0.1.1w`'s VBO snapshot, 256 KiB buffers, `fix67`,
  `fix68`, alloc trace and TLS 1.2.

### Open

- `FGNM00012_1794789420` SIGSEGV while opening the Kodi add-on repository
  is **not** fixed. The reduced series also removed the WIP repository
  parser/database rework that avoided loading the full `addons.xml`; it
  remains the main suspect. No signal entry in `crash.log`.
- `FGNM00012_1794791166` (22:06, `0.1.1y`) is a `std::bad_alloc` of 48 B
  during `Home.xml` load (`CGUIInfoManager::SplitInfoString`) with
  `flex=79 MB`, right after installing the PKG without a cold boot. The
  21:36 session had `flex=257 MB`. The guard (`ProcessSlow`) does not run
  during `CApplication::Initialize`. See
  `docs/sessions/2026-11-15-crash-34878-homexml.md`.
- `FGNM00012_1794792325` (22:25, `0.1.1y`) is another `std::bad_alloc`
  during `FrameMove` (`CSystemGUIInfo::GetLabel` →
  `CSettingsManager::GetInt` → `std::string`) while browsing the add-on
  repository. Coredump and crash video captured in
  `build/crash-now-2026-11-15/`.
- Root cause of the low `flex`: the PS4 shell UI (`SceShellUI` 287 MB,
  peak 871 MB; `SecureWebProcess` 31/525 MB; `orbis-jsc-compiler`
  10/358 MB) leaves Kodi with 58 MB. Cold boot and closing the PS4
  browser/installer are required before testing.
- The PVR M3U still fails with `SSL connect error(35)` (now with
  `net-tls12` removed) and the repository with
  `Curl: multi_init failed errno=22`; both are OOM-consistent. A curl
  `CURLOPT_ERRORBUFFER` is added to the next diagnostic build.
- **Thread/hang optimization is planned** (worker limits, stack sizing,
  native priorities, `steady_clock` audit): see
  `docs/sessions/2026-11-15-hilos-cuelgues.md` and the end-of-session
  section of `docs/sessions/2026-11-15-plan.md`.
- `0.1.1z` (diagnostic, uploaded, SHA `a5411d13…`) adds `mem-canary`
  (`/data/kodi-ps4/mem.log`), `thread-canary`
  (`/data/kodi-ps4/thread.log`), unconditional `alloc-fail` logging and
  the curl/OpenSSL error buffer. No release until console validation.

## [0.1.1x] — 2026-11-15 — 🟡 uploaded, pending validation

### Fixed

- **Screenshots.** `glReadPixels` was an empty stub and
  `CScreenshotSurfaceGLES` was never registered on PS4, so
  `GUI.TakeScreenshot`/L3 could not produce a PNG. `glReadPixels` now
  submits and waits for the current command buffer, detiles the active
  render target with `gpaTpInit`/`gpaTileSurfaceRegion`, flips Y and
  copies RGBA/BGRA/RGB with bounds checks. `CWinSystemPs4GLES` registers
  the GLES screenshot surface.
- **PVR planar 4:2:2/4:4:4.** The 8-bit planar path interleaved U/V and
  aliased the V sampler to U; the YV12 shader then sampled U as V. Only
  `YUV420P`/`YUVJ420P` keep the packed 4:2:0 path; 4:2:2/4:4:4 now use
  three independent `GL_LUMINANCE` planes. 10-bit paths and the
  validated 1080p H.264 path are unchanged.

### Changed

- Keeps `0.1.1w`'s VBO snapshot and clear scissor, `0.1.1u`'s flip wait,
  256 KiB buffers, `fix67`, `fix68`, alloc trace and TLS 1.2.
- Does **not** fix the 20:59 system crash
  `FGNM00012_1794787193` (`ExceptionCode 10`, coredump deleted by Crash
  Reporter) or the 224 B `bad_alloc`; see
  `docs/sessions/2026-11-15-crash-w-exception10.md`.

### Evidence

- `glshim.o`
  `8ae399f0a1648d93d5090ac5cb6f482e1aa08a3e3e660ea0b085d5856ec5e279`:
  `glReadPixels` `0x109fe0` (`ev_65b65c47…`), 69 blocks, 15 callees.
- Final ELF `glReadPixels` `0x49c90`:
  `0x49e07 sceGnmSubmitCommandBuffers`, `0x49f0d sceGnmSubmitDone`,
  `0x49f7d sceGnmFlushGarlic`, `0x4a217/0x4a259 sceGpaTpInit`,
  `0x4a32d sceGpaTileSurfaceRegion`.
- `CWinSystemPs4GLES::InitWindowSystem` `0x12c1b30` calls
  `CScreenshotSurfaceGLES::Register` `0x11ca90` at `0x12c1b4f`.
- PVR: `videorenderers/LinuxRendererGLES.cpp.obj` still exports
  `UploadPlanarYUVTexture`, `CreatePlanarYUVTexture` and
  `DeletePlanarYUVTexture`; the source gates packed 4:2:0 with
  `IsPacked420Format()`.

### Package

SHA-256 `0f1ccd27681a692b16e8e91febe47399ca1ee3e4f871435a26cc18af360256bc`,
592.510.976 bytes, uploaded to `/data/pkg/kodi-ps4-0.1.1x.pkg`.

## [0.1.1w] — 2026-11-15 — 🟡 uploaded, pending validation

### Fixed

- **Text flicker / missing keyboard rows.** `draw_common()` used VBO memory
  directly while GNM executes at present time. Kodi rewrites its font and
  GUI vertex caches before that; earlier labels could read another label's
  positions/colors (rapid flicker while moving the cursor, empty keyboard
  letter rows, blank `SettingsSystemInfo` labels). Every enabled attribute
  is now snapshotted into the frame arena at draw time, from client arrays
  or VBOs. Indexed draws use `max(index)+1` vertices and snapshot the index
  data too. The VBO range is bounds-checked before `memcpy`; an overflow is
  logged and the draw is dropped instead of reading out of range.
- **Clear scissor overwritten.** `0.1.1v` applied the dirty scissor before
  `clearcolortarget()`, but the clear utility's `setupviewport()` rewrote
  it to full screen. New `clearcolortarget_scissor()` /
  `cleardepthtarget_scissor()` apply the rectangle after the viewport and
  before the clear quad; `glClear()` uses them.
- **More controller utility.** Triangle → Y, L3 → screenshot, R3 →
  shutdown menu, right stick → volume/seek, touchpad click → context menu.
  The media remote merges the same buttons plus its existing
  arrows/enter/back/options. No Kodi UI/logic change; this is the port's
  `CPadPS4`/`PS4Input` platform layer.

### Changed

- Keeps `0.1.1v`'s `glClear` scissor, `0.1.1u`'s flip-status wait,
  256 KiB buffers, `fix67`, `fix68`, alloc trace and TLS 1.2 maximum.
- Does **not** change the 4→2 B RG8 NV12 path.
- Does **not** fix the separate `bad_alloc` of 224 B in
  `CURL::IsPicture()`/`CPicturesGUIInfo::GetLabel` during `VideoNav`
  directory loading; it is a C++ heap exhaustion (flex 53 MB), documented
  in `docs/sessions/2026-11-15-keyboard-flicker-input.md`.
- Buffer age remains the inherited `2` with three render targets; if a
  residual region flicker appears, test `GetBufferAge()=3` in the port's
  WinSystem separately.

### Evidence

- `glshim.o`
  `c97a209d4ce314aa8c9ec2821051ef8b0ad8c60263bc748c3cd1268dd8026d87`:
  `draw_common` `0x106030` (`ev_e6f3a3a2…`); `glClear` `0x1024f0`
  (`ev_de1d03ba…`).
- `misc.o`
  `8e0ccf19eadce30976e0d24ded1f3092bc2897c563b61ab41594e818669d5a22`:
  `clearcolortarget_scissor` `0x105590` (`ev_27dd0232…`),
  `cleardepthtarget_scissor` `0x1057f0` (`ev_210cd66a…`), impls
  `0x1053a0` (`ev_d7ac66ea…`) / `0x1055f0` (`ev_9a5ee68c…`).
  Rizin: `0x08005523 setupviewport → 0x0800553f SetScreenScissor`;
  `0x0800578d setupviewport → 0x080057a9 SetScreenScissor`.

### Package

SHA-256 `a98bbcfae5549c40ad0af223f99f60435e3545ca871e12d80aa239fa4afcf845`,
592.445.440 bytes, uploaded to `/data/pkg/kodi-ps4-0.1.1w.pkg`.

## [0.1.1v] — 2026-11-15 — 🟡 superseded

### Fixed

- `glClear` now applies the current scissor before
  `clearcolortarget`/`cleardepthtarget`. Kodi renders the GUI in dirty
  regions (`SetScissors(region)` → `RenderPass()` → `glClear`); the clear
  utility draws a full-screen quad, so without the scissor it wiped the
  whole target or reused the previous draw's scissor, producing bands and
  flicker in Settings and every dirty-region update.
- New `apply_screen_scissor(bool)` helper computes the intersection with
  the current render target, handles negative/overflowing rectangles and
  is shared by `glClear` and `draw_common`. `glScissor` values that extend
  beyond the target are intersected instead of shifted.
- REA: `glClear` `0x1024f0` (`ev_6a7b36c7…`/`ev_07d8dff5…`) and
  `clearcolortarget` `0x105390` (`ev_bba535fc…`/`ev_fb85a54d…`) had no
  `gnmDrawCmdSetScreenScissor`; `cleardepthtarget` same. The fix is in
  `docs/sessions/2026-11-15-settings-translators.md`.

### Changed

- Keeps `0.1.1u`'s flip-status wait, 256 KiB buffers, `fix67`, `fix68`,
  alloc trace and TLS 1.2 maximum.
- The 4→2 B RG8 NV12 path is unchanged and verified.

### Package

SHA-256 `7b4c2f6a9358cfaf50de00f463d857686a1bd0ccef78636bbe37ab37b0b60ad7`,
592.445.440 bytes, uploaded to `/data/pkg/kodi-ps4-0.1.1v.pkg`.

## [0.1.1u] — 2026-11-15 — 🟡 superseded

### Fixed

- `displayctx_wait_flip` now waits for the flip submitted by
  `displayctx_submit_flip` (`sceVideoOutGetFlipStatus()->num >=
  pending_flip_num`, 100 ms timeout) before the vblank wait. It used to
  wait only for a vblank while `pending_flip_num` was unused; with
  `pending 2` the CPU could reuse a buffer before VideoOut scanned it,
  producing vertical bands/tearing/flicker.
- `displayctx_submit_flip` clears `pending_flip_num` if SubmitFlip fails.

### Changed

- `net-buffer-kb` default returns to **256 KiB** (Kodi curl,
  `CURLOPT_BUFFERSIZE` and Python `sitecustomize`). 1 MiB consumed the
  flexible pool, pushed `flex` from 83 MB to 56 MB and caused 960 B/224 B
  `bad_alloc`. 512/1024 KiB remain opt-in.
- Keeps `fix67`, `fix68`, alloc trace, TLS 1.2 maximum and `tlsver`.
- The 4→2 B RG8 NV12 path is unchanged: `pitch=(width+63)&~63`,
  `rows=(height+7)&~7`, `dst_bpp=2`, `GNM_FMT_R8G8_UV_GA_UNORM`;
  `glTexSubImage2D` bounds verified with REA.

### Evidence

- REA `displayctx_wait_flip` `ev_0995904d…` and `submit_flip`
  `ev_6adb55a9…`; `glTexSubImage2D` bounds `ev_3c72947d…`; texture path
  `ev_64087ed4…`/`ev_b9dfacc4…`.
- `docs/sessions/2026-11-15-flicker-present.md`.

### Package

SHA-256 `5a048df1bc0b95390dadeb591496a7ff482a0439fea8a7242582498dd4bc6034`,
592.445.440 bytes, uploaded to `/data/pkg/kodi-ps4-0.1.1u.pkg`.

## [0.1.1t] — 2026-11-15 — ⛔ obsolete

### Fixed

- Reapplied **`fix67`**: `INFO::CSkinVariableString` now stores its
  immutable `vector<ConditionLabelPair>` in
  `std::shared_ptr<const vector>` instead of by value. The copy made by
  `CGUIInfoManager::GetSkinVariableString` for each GUI evaluation no
  longer clones the vector or every `CGUIInfoLabel`. This removes the
  **960 B `bad_alloc`** seen in 0.1.1s at
  `CGUIImage::UpdateInfo`/`CGUIImage::UpdateVisibility` while opening the
  Videos/FOSDEM list.
- The same change makes `RegisterSkinVariableString` and
  `m_skinVariableStrings` growth cheap; the pairs are read-only after
  skin load.

### Added / changed

- Keeps the network work from 0.1.1s: `net-tls12` now sets the **maximum**
  TLS 1.2 (`CURL_SSLVERSION_MAX_TLSv1_2`), 1 MiB socket/curl/Python
  buffers (`net-buffer-kb`), and `tlsver=` in the PS4NET canary.
- Keeps `fix68` safe guard, `PS4AllocTrace` and the pre-opened crash-log
  descriptor from 0.1.1r.
- P0/P1 and the **NV12 4→2 B RG8** path are unchanged.

### Known issue

- The 1 MiB socket buffers (actual 512 KiB) pushed `flex` to 56 MB; the
  next GUI string allocation (224 B in `CURL::IsPicture` /
  `CPicturesGUIInfo::GetLabel`) failed. Superseded by 0.1.1u.

### Package

SHA-256 `c7789238bf38b14308d72a4f9aab790cad7eaa43c45e7169d03f4e7973b503ff`,
592.445.440 bytes. Docs: `docs/sessions/2026-11-15-fosdem-crash.md` §11,
`docs/sessions/2026-11-15-flicker-present.md`.

## [0.1.1s] — 2026-11-15 — ⛔ obsolete

### Added / changed

- `net-tls12` corrected to force the TLS 1.2 maximum, not only the
  minimum.
- Socket/curl/Python buffers raised from 256 KiB to 1 MiB; with ~300 ms
  RTT, 256 KiB capped the window at ~7 Mbps.
- `tlsver=` added to the PS4NET canary.
- `net-buffer-kb` runtime override (64..2048).

### Known issue

- Opening the Videos list hit a 960 B `bad_alloc` in
  `CSkinVariableString` at `flex=55 MB` / `direct=4.58 GB`; the missing
  `fix67` was the cause. Superseded by 0.1.1u.

### Package

SHA-256 `0f1a79bd0c3840fac57c063b09f62d8d3bc113406fcfe8f233c0af5928b71e08`,
592.445.440 bytes. Obsolete; do not use for the list test.

## [0.1.1r] — 2026-11-15 — 🟢 stable fallback

### Fixed / added

- Crash handler opens `crash.log` once at install time; the SIGSEGV/
  terminate signal and fault address can be written even if PFS is busy.
- `fix68` guard uses the normal grace period:
  `CleanupUnusedImages(false)` + `FreeUnusedTextures(5000)`; it does not
  delete textures that may still be referenced later in the frame.
- Guard logs both `flex` and `direct`; `PS4AllocTrace` threshold lowered
  to 16 MB to catch 4K RGBA/RG8 images.
- Keeps P0/P1, `sitecustomize`, net canary and `disablehttp2`.

### Evidence

- 24 min session (18:44–19:12) with no crash; `flex=83 MB`,
  `direct=4415 MB`; normal application exit.
- Network baseline to FOSDEM: first `Stat` 19.3 s (TLS 11.57 s), second
  reused `Stat` 10.5 s TTFB; PC 5 GHz same URL 1.15 s. The 30 s setup is
  the TLS/HTTP establishment, not the video stream.
- Docs: `docs/sessions/2026-11-15-fosdem-crash.md` §10,
  `docs/sessions/2026-11-15-red-latencia.md`.

### Package

SHA-256 `e4b6f9de8159f78a58be1ca23a7fa697abf21950ef5aff9f616f66956aca42c0`,
592.445.440 bytes.

## [0.1.1q] — 2026-11-15 — ⛔ diagnostic

- Added `PS4AllocTrace` (`operator new` failure/big-allocation log),
  `fix68` guard at 160 MB and `port/python/sitecustomize.py` for Python
  sockets.
- The 96 B failure was `CWeatherManager::OnJobComplete` → `CSettings::Save`
  (TinyXML), caught by `CJobManager`; the fatal close was a separate
  SIGSEGV while loading the Videos list. The crash handler had no
  pre-opened descriptor.
- Superseded by 0.1.1r.
- SHA-256 `1148ad9a4c0fb6c06aade6a289b906a78b16d5c13c33e68e6a244477ea52735f`,
  592.445.440 bytes.

## [0.1.1p] — 2026-11-15 — ✅ fallback

- P0/P1 render fixes plus the PS4NET network canary (off by default).
- P0: font atlas cache flush/UV fix; clean small text.
- P1: NV12 chroma RG8 2 B/texel (`GNM_IMG_DATA_FORMAT_8_8`, `0xA20003`),
  U→G/V→A; 59.9 fps; `PS4_GL_LA_RGBA8` remains the 4 B fallback.
- SHA-256 `4cb3ed1e0f3001f17e49287bc063324e15f4a3315f76177607037236f579c901`,
  592.379.904 bytes.

## [0.1.1o] — 2026-11-15 — ✅ P0/P1 validated

- P0 font atlas correction and P1 NV12→RG8 4→2 B translation.
- SHA-256 `b39635df…` (full hash not preserved after the package was
  removed; see `docs/sessions/2026-11-15-render-paridad-p0-p1.md`).
- Superseded by 0.1.1p (adds the network canary).

## [0.1.1n] — 2026-11-14/15 — 🧪 diagnostic

- Diagnostic build: scissor re-enabled after the video pass, MSS 1400,
  crash handler gated by `/data/kodi-ps4/crash-handler`.
- Rebuilt on 2026-11-15 from the `0.1.1m` base; earlier `0.1.1n` candidates
  (`a4b2dfbf…` and the font/`GL_ALPHA` attempt) were withdrawn.
- SHA-256 `a2a81be8f0016d901688ac6e1129201c5f5879adcf99d5791534161d956b5fed`.

## [0.1.1m] — 2026-11-14 — ✅ release

- PSSL reflection names fixed (`pfs_name` validates against the whole
  PSB); the menu is visible and small text is clean.
- No canaries, no magenta fill, normal Kodi splash.
- SHA-256 `b9fb875d66d8a3889a732a63b6e0f8b9cd9b969531e067b07afccf2ef4a885f8`.

## [0.1.1l] — 2026-11-14 — 🧪 canary

- PSSL reflection-name fix; menu visible.
- SHA-256 `713176b57380ecfa8ca7af7e2fe54d5b7e947c2df995b85881b76ce68bdc2af1`.

## [0.1.1k] — 2026-11-14 — 🧪 canary

- Magenta fill limited to 4 frames; `clears=N` per present.
- SHA-256 `db1ea87433e733d4906baa36bad5aec357305184471d738ff0ef755f6ff4e970`.

## [0.1.1j] — 2026-11-14 — 🧪 canary

- Texture/sampler/magenta probes; scanout confirmed; texture data
  non-zero.
- SHA-256 `9a5526c9bd66cdc11eb12302eeeeb72b9f7f9f4a06247b45933a44df819abc56`.

## [0.1.1i] — 2026-11-14 — 🧪 canary

- Render sequence canary: draw/present/flip mask and 60-frame heartbeat.
- SHA-256 `0937b937b0d1939a03cbe2937e0365fec9aaf45dd84e29d0a8f4d9d720cc98a9`.

## [0.1.1h] — 2026-11-14 — 🧪 diagnostic

- GLES translator: copy client-side vertex arrays into the shim arena;
  expand 8-bit indices to 16-bit; `pfs_name` bounds fix.
- Black-screen investigation; superseded by the PSSL fix in 0.1.1l/m.
- SHA-256 `dcdc8b93a626bd07d69aa18b5e2cea64772fed845f238c36e42ff8f2cd40a971`.

## [0.1.1g] — 2026-11-14 — 🧪 diagnostic

- Orphan SQLite lock cleanup and 10 s busy limit; first boot reached
  `MyVideoNav`; the second boot exposed the black-screen issue.
- SHA-256 `261112a3889fedbc0176ace2ef40b46c5eed6495bdcbb418ec9ecb99bf4757de`.

## [0.1.1f] — 2026-11-14 — ✅ validated

- Visible console title `KODI`; repository catalog query.
- SHA-256 `6ab0fb988931160e17c8030226b461ed1e6d6e5fb3f2ba26ea08e2446e1858c6`.

## [0.1.1e] — 2026-11-14 — ✅ validated

- SQLite `temp_store=MEMORY`; repository catalog completes.
- SHA-256 `014e08880c734a19c1cda7cd887ae1f143f2c7992174a9d71e51a446bff12a8e`.

## [0.1.1d] — 2026-11-14 — ✅ validated

- Addon memory accounting and SQLite cache limits; GUI 59.9 fps;
  `OnJobComplete` errors gone.
- SHA-256 `b65c23b7377d997e5caf483538b578392a3eb6638e12f25d3c7c3a08f41fb127`.

## Internal fix numbers

`fix61`–`fix68` are engineering milestones, not package versions. The
memory progression (addon repository/SQLite, `CGLExtensions`,
`CSkinVariableString`, `fix68` guard) is documented in
`docs/PS4-MEMORY-AUDIT.md` and
`docs/sessions/2026-11-13-crash-fix61-memoria.md`. `fix67` was missing
from the clean series and was re-applied in 0.1.1t.

## [0.1.1] — 2026-11-14

> Base RC2 package; the 0.1.1d–t variants above are the later
> console iterations.

Stability and network hardening on top of 0.1.0.

### Fixed

- `glshim`: validate the PSSL blob length before reading the shader
  reflection table; reject oversized reflection counts, unterminated
  names and uniform offsets beyond the 4 KiB constant buffer.
- `glshim`: bound the shader code and stage sizes against the validated
  blob length before copying them into GPU-visible memory.
- FFmpeg: try IPv4 first for transient DNS failures, with three attempts
  and a shorter backoff; `AF_UNSPEC` is only a fallback. This avoids
  wasting up to 2.25 s on a console without an IPv6 route.
- Shader blobs: regenerate the RC2 GUI/video set and make the package
  step reject stale or incomplete `build/shaderbin` contents. This fixes
  the `Invalid GUI Shader selected` / black-GUI failure seen in the first
  0.1.1 console run.

### Added

- PS4 knowledge-base links for Obliteration, PS Multi Tools, ftpdump and
  the GitHub `ps4` topic (`docs/ps4-homebrew-links.md`).
- Extended the knowledge base with the PS4 Mach-O loader, FW 13.52 kernel
  research, YoRHa kernel debugger, `ps4-kexec`, the 13.04 UFS/FFS integer
  overflow analysis and the 4.55 BPF exploit write-up.

### Pending

- Console validation of the 0.1.1 PKG.

## [0.1.0] — 2026-11-14

Kodi base updated to **22.0 RC2 Piers** (`22.0rc2-Piers`,
`d686683a55d50e576dd282f53fb2bf9914931b38`).

### Changed

- Rebased the 38-commit port series onto the Kodi 22.0 RC2 release branch.
- Resolved branch-divergence conflicts in add-on resources, GUI text
  layout, Blu-ray playlist helpers and the GLES shader binder.
- Kept the RC2 MediaType and ISO-3166 implementations where the master
  branch contained newer APIs not present in the release branch.
- Replaced master-only C++20 helpers (`std::views::values`,
  `std::views::drop`, `std::in_range`, `std::cmp_less_equal`) with
  SDK-compatible code.
- Made the ISO-3166 alpha-3 table construction non-constexpr because the
  PS4 `ranges` shim does not provide a constexpr `sort`.
- Replaced the master-only GLES pack-pass quad API with a client-side unit
  quad in `LinuxRendererGLES.cpp`.
- Removed master-only `RunIteration` profiling from the RC2 application
  path; the PS4 frame profiler definitions remain available.
- `FindFFMPEG.cmake` now copies the PS4 FFmpeg patches `009`–`014` into
  the FFmpeg build tree.

### Pending

- Console validation of the RC2 PKG.
- Review of the upstream overlap report (886 files). `origin/master` is
  1410 commits ahead of the RC2 divergence point, so the report is a
  master-side change list, not an RC2-to-master diff.

## [0.0.1] — 2026-11-14

First versioned release of the repository.

### Added

- `build.sh` at the repository root: PKG build with host OS detection,
  version injection and a privacy check.
- `VERSION`, `CHANGELOG.md` and `PRIVACY.md`.
- `scripts/privacy-check.sh`: blocks `userdata`, M3U/EPG lists, logs,
  databases, keys and private addresses from being packaged.
- Master plan `docs/PLAN-MAESTRO-2026-11-14.md` and audit
  `docs/sessions/2026-11-14-auditoria.md`.

### Changed

- `port/`, documentation, scripts and Python patches are now tracked by Git.
- Hardened the GLES/GNM shim (`memalloc`, `displayctx`, `glshim`): texture
  limits, negative sizes, offset overflows and the VideoOut RIP-relative
  pointer are validated.
- `package-port.sh` propagates `VERSION` to the PKG SFO.

### Pending

- Console validation of this version.
- Fix the boot-time `bad_alloc` (`fix68`).
- Complete review of the 94 upstream overlaps.
