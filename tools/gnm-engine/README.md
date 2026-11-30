# gnm-engine — motor de render GPU para Kodi PS4

Motor de render propio sobre **sceGnm + sceVideoOut** (sin Piglet/OpenGL)
para el port de Kodi a PS4. Este directorio es el banco de pruebas que
valida el pipeline que después se integra en Kodi.

## Estado

**Funciona en hardware (2026-11-02):** quad texturizado con el splash de
Kodi (625×625 PNG), centrado y con proporción correcta, presentado por
VideoOut. Una vez por frame: clear, VS/PS `.sb` (compilados offline con
`glslc` + `psbc`), sampler + textura lineal RGBA8 sRGB, VBO con posición y
UV, `DrawIndexAuto(6)`, flip.

Piezas del pipeline ya validadas:

- `displayctx` (sceVideoOut): 1920×1080, un render target, flip por frame.
- Textura 2D lineal subida desde PNG en memoria (pitch = ancho *padded*).
- Descriptor sets por `gnmDrawCmdSetPointerUserData` (VS: fetch + VBOs;
  PS: textura + sampler).
- Fetch shader generado por `gnmCreateFetchShader` a partir de las
  semánticas del `.sb`.
- Sincronización con `EventWriteEop` + label y `sceGnmSubmitDone`.

## Compilar y probar

Requisitos: toolchain OpenOrbis, `opengnm` + `psbc` en `/tmp/kodi-ps4`
(`./scripts/setup-psbc.sh` los recrea).

```bash
cd tools/gnm-engine
export OO_PS4_TOOLCHAIN=$HOME/ps4sdk/OpenOrbis/PS4Toolchain
export DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1
export LD_LIBRARY_PATH=$HOME/proyectos/kodips4/tools/ssl-compat
make GLSLC=glslc PSBC=/tmp/kodi-ps4/psbc/psbc \
     RUNTIME_MODULE_DIR=$OO_PS4_TOOLCHAIN/samples/graphics/sce_module
# PKG: IV0000-FGNM00010_00-GNMENGINE0000000.pkg
```

Subir con `scripts/console-pkg.sh push ... gnm-engine.pkg`, instalar y
lanzar en la consola. El log de etapas queda en `/data/gnm-engine.log`.

## Trampas ya resueltas (no repetir)

1. **`gnmCreateVertexBuffer` recibe nº de VÉRTICES**, no bytes
   (`numelements`). Pasar `sizeof(vertices)` corrompe el fetch y cuelga la
   GPU (CE-34878-0).
2. Hay que **empaquetar `assets/misc/clear.frag.sb`**: `initclearutility`
   lo carga al arrancar; sin él la app sale antes de crear la ventana.
3. Las texturas lineales deben tener **pitch múltiplo de 64/8**: la PNG se
   paddea a 640×632 y las UVs se recortan al área real (625×625).
4. `PkgTool.Core` necesita `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1`;
   `pkg_build` necesita `LD_LIBRARY_PATH=tools/ssl-compat` (libssl 1.1).
5. Los módulos runtime (`libc.prx`, `libSceFios2.prx`) no están en
   `$TOOLCHAIN/bin/data/modules`; usar
   `$TOOLCHAIN/samples/graphics/sce_module`.

## Fase 2 — shim GLES sobre GNM para Kodi

Objetivo: sustituir Piglet por este motor implementando el subconjunto de
GLES2 que usa la GUI de Kodi, con la misma API (`glClear`, `glDrawElements`,
`glBindTexture`, `glUniform*`, …) para no tocar `guilib`.

Inventario inicial (a completar con `grep` en `guilib`/`rendering/gles`):

- Estado: `glEnable/Disable` (BLEND, SCISSOR_TEST, DEPTH_TEST),
  `glBlendFunc(Separate)`, `glScissor`, `glViewport`, `glClearColor`,
  `glClear`, `glColorMask`, `glDepthMask`.
- Texturas: `glGenTextures/DeleteTextures/BindTexture/ActiveTexture`,
  `glTexImage2D/TexSubImage2D/TexParameteri`, `glPixelStorei`,
  `glGenerateMipmap` si la skin lo usa.
- Geometría: `glGenBuffers/BindBuffer/BufferData/BufferSubData`,
  `glVertexAttribPointer/EnableVertexAttribArray`,
  `glDrawArrays/glDrawElements`.
- Shaders: objetos/programas (`glCreateShader`, `glShaderBinary`,
  `glCompileShader`, `glLinkProgram`, `glUseProgram`,
  `glGetUniformLocation`, `glGetAttribLocation`, `glGet*iv`, `glGetError`).
- Uniforms: `glUniform1f/4f/Matrix4fv/1i` → constant buffer GNM
  (`IMM_CONSTBUFFER`/descriptor), con reflexión desde nuestras tablas PSSL.
- FBOs/ReadPixels solo si aparecen en la GUI (efectos/captura).

Plan de integración:

1. Implementar el shim en `tools/gnm-engine/glshim/` con los entry points
   mínimos, sobre el pipeline ya validado.
2. Sustituir en el build de Kodi los imports de `libScePigletv2VSH` por el
   shim (o envolverlos con la misma firma).
3. El `CWinSystemPs4GLES` deja de usar EGL; crea el contexto del shim
   (render targets + video out) y `PresentRenderImpl` hace el flip.
4. Validar en consola por hitos: splash → ventana del skin → fuentes →
   vídeo (yuv2rgb con los blobs ya generados por `gen-shader-bins.py`).

## Hito A cumplido (2026-11-02)

`glshim/` (v0) + `glshim-test/`: el splash de Kodi se dibuja llamando a la
API estilo GLES (`glClear`, `glGenTextures/BindTexture/TexImage2D`,
`glGenBuffers/BufferData`, `glEnableVertexAttribArray/VertexAttribPointer`,
`glDrawArrays`, `glEnable(GL_BLEND)`, `glBlendFunc`) sobre GNM +
`sceVideoOut`. **Validado en consola: el logo se ve.**

Estado del shim v0:

- Implementado: clear, viewport/scissor (estado), blend, texturas RGBA8
  lineales (pitch padded), ARRAY_BUFFER VBOs, atributos float,
  `glDrawArrays` con el programa fijo quad.vert/quad.frag, present.
- Limitaciones conscientes: un único programa fijo; sin uniforms; sin
  `glShaderBinary`/programas de Kodi; un solo draw por present (los draws
  se acumulan en el command buffer hasta el flip, pero el estado por draw
  se aplica completo); sin FBOs/ReadPixels.
- Trampa corregida: los `GnmBuffer` descriptores deben estar en memoria
  **GPU-visible (garlic)**; en la pila, la GPU lee memoria no mapeada y la
  app muere (CE-34878-0).

Siguiente (Hito B): programas desde los blobs de Kodi
(`glShaderBinary` + tablas PSSL para uniforms/atributos), constant buffer
por programa (`IMM_CONSTBUFFER`), y sustituir Piglet en el build de Kodi
(EGL→shim, `eglSwapBuffers`→flip).

## Hito B — estado (2026-11-02)

El shim ya **enlaza los shaders reales de Kodi** y resuelve la reflexión:

- `glShaderBinary` acepta el contenedor Piglet (magic `E891BC71`) y extrae el
  psb; el stage header está en `psb + 36 + 16` (tras PsslBinaryHeader+Shdr).
- `glGetAttribLocation`: `m_attrpos..m_attrsnap` → 0..4 (tabla de atributos
  del **VS**, no del FS).
- `glGetUniformLocation`: VS y FS por separado; los offsets del PS se
  codifican por encima de `0x20000` y los samplers en `0x10000+i`.
- Constant buffers independientes por etapa (los bloques push-constant de VS
  y PS empiezan en 0; compartirlos colisionaba).
- `glLinkProgram` OK (`link=1`).

**Hito B completado.** El logo se dibuja en consola con los shaders reales
de Kodi (`gles_shader.vert` + `gles_shader_texture.frag`). Tres hallazgos
clave, todos corregidos:

1. El código del shader debe copiarse a memoria GPU y reubicarse con
   `gnmVsRegsSetAddress`/`gnmPsRegsSetAddress` (+ `spibaryccntl = 0` en PS),
   exactamente como `loadvshader`/`loadpshader` de los ejemplos.
2. La reflexión se parsea del **psb completo** (no de la copia del stage):
   el stage header está en `psb+36+16` y las tablas PSSL detrás del código.
3. `IMM_CONSTBUFFER` **no** lleva un descriptor V#: lleva un puntero de 64
   bits a los datos (el shader hace `s_mov s0,s7; s_mov s1,s8;
   s_load_dwordx4 [s0:s1]`). Pasar un `GnmBuffer` deja las matrices a cero y
   la geometría degenera (pantalla gris). Los resource tables (tipo 28) sí
   llevan descriptores; los push-constants, punteros.

Verificado también con un shader propio (`push.vert.sb`, `IMM_CONSTBUFFER`
slot 7) que usa `layout(push_constant) uniform { mat4 m; }`: pinta el logo.

Siguiente: integrar el shim en Kodi sustituyendo Piglet (EGL→shim,
`eglSwapBuffers`→flip) con todos los addons, y después GUI/fuentes/audio/
input/vídeo.

## Integración en Kodi (2026-11-02)

`glshim/` compila como `libglshim.a` (GLES2 + EGL sobre sceGnm) y Kodi la
enlaza en lugar de `libScePigletv2VSH`. El ELF resultante no tiene símbolos
GL/EGL sin resolver ni `DT_NEEDED` de Piglet. `eglSwapBuffers` hace submit +
flip de VideoOut; el motor se inicializa en el primer `glClear` (o en un
constructor `.init_array`, para abrir VideoOut antes de que Kodi inicialice
el resto).

Estado: la app de test `FGNM00011` valida todo el camino (logo en consola),
pero el **proceso de Kodi se bloquea en `sceVideoOutOpen`**. Se han
descartado librerías de sistema, orden de `DT_NEEDED`, TITLE_ID/CONTENT_ID,
categoría SFO, constructores y tiempo de apertura. Detalle de los
experimentos y siguientes pasos:
`docs/sessions/2026-11-02-videoout-block.md`.

Build:

```bash
make -C tools/gnm-engine/glshim          # libglshim.a
# enlazar Kodi con libglshim.a + libopengnm.a + SceGnmDriver + SceVideoOut
```
