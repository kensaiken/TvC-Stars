# TvC Stars

Port nativo para PC (Windows) de **Tatsunoko vs. Capcom: Ultimate All-Stars** (Wii) mediante recompilación estática.
El código PowerPC del juego se traduce a C y se compila como un `.exe` de Windows que corre de forma nativa,
con un runtime propio (gráficos Vulkan / DirectX 11 / OpenGL, audio, mandos, guardado). No es un emulador.

> **Este repositorio no contiene ningún archivo del juego.** Necesitas tu propia copia del disco
> (versión PAL, `STKP08`). El código del juego se genera en tu PC a partir de tu disco durante la compilación.

*Native Windows port of Tatsunoko vs. Capcom: Ultimate All-Stars via static recompilation. No game files are included:
you need your own PAL (STKP08) disc; the game code is generated locally from it at build time.*

## Autor y descarga oficial

**TvC Stars — por ilesraider.** La única descarga oficial es la de este repositorio:
[github.com/kensaiken/TvC-Stars/releases](https://github.com/kensaiken/TvC-Stars/releases).
Si lo has descargado de otra página, puede estar modificado o presentarse como obra de otra persona.

Cada versión publica un `SHA256SUMS.txt` con la huella del instalador. Desde la 0.5.3, esa lista y el propio
instalador llevan además la firma digital del autor (ECDSA P-256): un instalador alterado se niega a instalar, y el
launcher solo acepta actualizaciones firmadas. Es una firma del proyecto, no un certificado de Windows, así que
Windows puede seguir mostrando «editor desconocido».
Para comprobarlo a mano: `certutil -hashfile TvC_Stars_Instalador_vX.Y.Z.exe SHA256`
y compara el resultado con el de `SHA256SUMS.txt`.

*TvC Stars by ilesraider. Official downloads only from this repository's Releases page; each release ships a
`SHA256SUMS.txt`. Since 0.5.3 the list and the installer are signed by the author: a modified installer refuses to run
and the launcher only accepts signed updates. Forks must create their own key with `tools/firmar.py new`.*

## Características

- 60 fps estables y ritmo suave (en pantallas de 144/165 Hz pone 120 Hz mientras juegas).
- Tres motores gráficos: **Vulkan** (por defecto), **DirectX 11** y **OpenGL**, elegibles en el menú F1.
- Resolución interna automática o configurable (hasta 8x), antialiasing MSAA, filtrado anisotrópico.
- Filtro de nitidez (CAS) o filtro CRT; contorno de personajes ajustable.
- Pantalla panorámica 16:9 o 4:3.
- Vídeos de la intro y la galería con audio y escalado bicúbico.
- Mandos nativos: **Xbox (XInput), DualSense/DualShock 4 y Switch Pro**, sin DS4Windows ni Steam.
- Cualquier otro mando, stick arcade o adaptador: **F1 → Juego → Configurar mando** y pulsa cada botón cuando te lo pida.
- Los iconos de los menús se adaptan al mando conectado (PlayStation, Xbox o Switch).
- Disposición por defecto: □ flojo, △ medio, ○ fuerte, ✕ ayudante.
- Teclado para dos jugadores, botones reasignables en `tvc.ini`.
- Menú de opciones en el juego (**F1**), capturas de pantalla (**F12**).
- **Hakushon Daimao jugable** y **banda sonora japonesa** (opcional): se crean en tu PC a partir de tu disco japonés (*Cross Generation of Heroes*), al instalar o desde el launcher.
- Ilustraciones de los personajes al triple de resolución, creadas en tu PC durante la instalación.
- Instalador, launcher, menú F1 y online en 9 idiomas.
- **El juego traducido** (menús, historia, frases de victoria, tienda, galería y rótulos) al español, francés, italiano, alemán, catalán y gallego: sigue el idioma del menú F1.
- Desbloquear todo (F1 > Juego) sin modificar la partida guardada.
- Comprobación de archivos al arrancar, con reparación automática desde el launcher.
- Carpeta `mods`: sustituye cualquier archivo del disco por su misma ruta.
- Packs de texturas HD en formato Dolphin (carpeta `textures`) y volcado de texturas.
- Partidas guardadas normales (carpeta `juego\nand`).
- Bajo consumo de CPU: el hilo del juego duerme cuando no tiene trabajo.

## Requisitos

- Windows 10/11 de 64 bits y una GPU con Vulkan 1.3, DirectX 11 u OpenGL 4.3.
- Tu disco de Tatsunoko vs. Capcom: Ultimate All-Stars **PAL (STKP08)** volcado a ISO/WBFS/RVZ.
- Con el instalador no hace falta nada más. Para compilar a mano:
  - [Python 3](https://www.python.org/)
  - [CMake](https://cmake.org/) 3.20+ y [Ninja](https://ninja-build.org/)
  - [llvm-mingw](https://github.com/mstorsjo/llvm-mingw/releases) (clang para Windows, versión `ucrt-x86_64`), en el `PATH`

## Instalación (recomendada)

Descarga `TvC_Stars_Instalador_vX.exe` de [Releases](https://github.com/kensaiken/TvC-Stars/releases), ábrelo, elige tu
copia del juego (ISO, RVZ o WBFS) y la carpeta, y pulsa **Instalar**. Lleva dentro todo lo necesario (compilador, Python,
DolphinTool): extrae el disco, traduce el código y compila en tu PC (10-25 minutos). Crea accesos directos y desde el mismo
instalador se puede **actualizar** (descarga la última release) o **desinstalar**.

## Compilar a mano

1. **Extrae la partición de datos del disco.** Con Dolphin: clic derecho en el juego → *Propiedades* →
   *Sistema de archivos* → clic derecho en la partición de datos → *Extraer toda la partición*.
   Debe quedar una carpeta (por ejemplo `C:\Juegos\TvC\DATA`) con `sys\main.dol` y `files\` dentro.
   También sirve `wit extract`.
2. **Compila:**
   ```
   build.bat "C:\Juegos\TvC\DATA"
   ```
   El script comprueba que `main.dol` es la versión soportada, genera el código C del juego (`gen\`),
   compila `tvc.exe` y monta la carpeta lista para jugar en `build\TvC_Stars` (copia también los datos del juego).
3. **Juega:** `build\TvC_Stars\Jugar.bat`. Puedes mover esa carpeta donde quieras.

Los motores Vulkan y DirectX 11 necesitan estas dependencias en `third_party/` (sin ellas se compila solo con OpenGL):
```
git clone --depth 1 https://github.com/KhronosGroup/Vulkan-Headers third_party/Vulkan-Headers
git clone --depth 1 https://github.com/KhronosGroup/glslang third_party/glslang
git clone --depth 1 https://github.com/KhronosGroup/SPIRV-Cross third_party/SPIRV-Cross
```
El instalador se genera con `tools/pack_installer.sh <carpeta herramientas> <salida.exe>`.

## Online con rollback

En el menú principal, la opción de Nintendo Wi‑Fi Connection se llama ahora **ONLINE ROLLBACK** (el rótulo se compone en el propio juego con letras de los otros rótulos del menú; no se distribuye ningún gráfico).

- Uno elige **Crear partida**: la ventana muestra **códigos de sala** (la IP cifrada, nunca la IP en claro): uno de red local / VPN y uno de internet (STUN).
- El otro elige **Unirse con código** y lo escribe (teclado, Ctrl+V o mando).
- Si los routers bloquean el primer paquete, el que se une ve un **código de respuesta**; el anfitrión lo escribe y abre camino (UDP hole punching).
- **Nombre**: tu nick, que verá el rival.
- Los dos juegos se reinician en modo online. El netcode es rollback estilo GGPO: predicción, instantánea por fotograma, resimulación de hasta 8 fotogramas y sincronización de ritmo.

Si aun así no conectáis, usad **Radmin VPN**, Hamachi o ZeroTier (el código de Radmin sale marcado), o abrid el puerto UDP 7777 de quien crea la partida.
`tools/lobby/lobby_server.c` es un servidor de salas opcional (emparejamiento, NAT punch y puente); se activa con `lobby=servidor` en `tvc.ini`.

## Controles

| Acción | PlayStation | Xbox | Switch Pro | Teclado J1 |
|---|---|---|---|---|
| Golpe flojo | □ | X | Y | A |
| Golpe medio | △ | Y | X | S |
| Golpe fuerte (OK) | ○ | B | A | D |
| Ayudante / cambio (Atrás) | ✕ | A | B | F |
| L+M+H | R1 | RB | R | Q |
| Start | Options | Menu | + | Enter |
| Menú de opciones | Create | View | − | F1 |

El jugador 2 usa el segundo mando o el teclado numérico. Todo se puede cambiar en `tvc.ini`.

## Configuración (`tvc.ini`)

| Clave | Valores |
|---|---|
| `scale` | Resolución interna: 0 = automática según el monitor y la memoria de la gráfica, 1-8 = múltiplos de 480p |
| `msaa` | Antialiasing: 0, 2, 4, 8 |
| `aniso` | Filtrado anisotrópico: 1–16 |
| `filter` / `sharpness` | 0 ninguno, 1 nitidez, 2 CRT / intensidad 0–100 |
| `outline` | Grosor del contorno (100 = como en Wii) |
| `widescreen` | 1 = 16:9, 0 = 4:3 |
| `ui_lang` | Idioma del menú F1, el launcher y el online (-1 = el de Windows) y de los textos y rótulos del propio juego: español, francés, italiano, alemán, catalán y gallego (en japonés y en partidas online los textos siguen en inglés) |
| `refresh` | 1 = pasar pantallas de 144/165 Hz a 120 Hz mientras juegas |
| `pads` | `auto`, `ps`, `xbox`, `switch` (iconos de los menús) |
| `hires` / `dumptex` | Cargar texturas HD / volcar texturas del juego |
| `texup` | Suavizar las texturas originales ampliándolas al cargarlas (0/1) |
| `shadows` | Sombras suaves en los personajes (1, por defecto) o con cortes duros como en la Wii (0) |

## Estado

Versión 0.5.5: el juego completo es jugable (arcade, versus, entrenamiento, supervivencia, galería, vídeos, guardado) y online con rollback.
Si notas bajones, juega con `Jugar_diagnostico.bat` y adjunta el `diag.txt` en un *issue*.

## Cómo funciona

- `tools/emit.py` traduce cada función PowerPC de `main.dol` a C (`gen/rc_*.c`); `tools/postpatch.py` aplica los parches a mano.
- `runtime/` implementa el hardware y el sistema de la Wii a alto nivel: GX (`gx.c`, `render.c`, `tex.c`) con shaders comunes (`gx_shaders.c`) y motores `rb_vk.c` (Vulkan 1.3), `rb_dx.c` (DirectX 11) y `rb_gl.c` (OpenGL 4.3),
  audio DSP/AX (`ax.c`), mandos SI (`si.c`), IOS/NAND/disco (`ios.c`), hilos y temporizadores del SO (`os.c`), menú (`menu.cpp`).
- `symbols.txt`, `funcs.txt` y `hle.txt` contienen solo direcciones y nombres de funciones.

## Apoya el proyecto

- Twitch: [ilesraider](https://www.twitch.tv/ilesraider)
- Patreon: [ilesraider](https://www.patreon.com/cw/ilesraider/membership)

## Licencia

Desde la versión 0.5.0, [PolyForm Noncommercial 1.0.0](LICENSE): puedes usar, estudiar, modificar y compartir el código sin fines comerciales, conservando el aviso de autoría («TvC Stars, por ilesraider»). No se permite venderlo. Las versiones hasta la 0.4.3 se publicaron con licencia MIT y la conservan. Los componentes de terceros mantienen sus propias licencias. La letra de los menús es Russo One, de Jovanny Lemonad (SIL Open Font License 1.1, incluida en `runtime/russo_one.h`).

## Aviso legal

Proyecto de fans sin ánimo de lucro, sin relación con Capcom, Tatsunoko Production ni Nintendo.
Tatsunoko vs. Capcom y todos sus personajes son marcas de sus respectivos propietarios.
No se distribuye ningún código, imagen, sonido ni otro dato del juego: hace falta una copia legal propia.
