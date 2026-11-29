# Pintura New 3DS (`n3ds-paint`)

Aplicacion homebrew sencilla para **Nintendo New 3DS / New 2DS** (compatible tambien con 3DS / 2DS clasica y emuladores como Azahar/Citra) para dibujar con el lapiz tactil y guardar/cargar pinturas directamente en la tarjeta SD.

## Caracteristicas

- **Lienzo tactil de `320 x 208`** con trazos suaves interpolados y 5 grosores de pincel (`1`, `2`, `4`, `7`, `11` px).
- **Modo rapido de New 3DS**: activa `osSetSpeedupEnable(true)` (804 MHz + cache L2) y soporte de botones `ZL` / `ZR`.
- **Herramientas en barra tactil inferior**:
  - **Paleta de 16 colores** + vista previa del color activo.
  - **`P` (Pincel)**: dibuja con el color seleccionado.
  - **`B` (Borrador)**: borra al color de fondo (blanco).
  - **`R` (Relleno)**: bote de pintura (flood fill iterativo).
  - **`G` (Gotero)**: captura cualquier color del lienzo.
  - **`DES` (Deshacer)**: historial de hasta 10 pasos.
  - **`-` / `+`**: ajustar grosor del pincel.
  - **`CLR`**: limpiar el lienzo (se puede deshacer).
  - **`SAV`**: guardar dibujo en `sdmc:/3ds/paintings/dibujo_001.bmp`, `dibujo_002.bmp`, etc.
  - **`OPN`**: abrir galeria en pantalla superior para cargar dibujos `.bmp` guardados.

## Controles fisicos

| Boton | Funcion (Modo Pintura) | Funcion (Modo Galeria) |
|---|---|---|
| Lapiz tactil | Pintar / usar barra de herramientas | Cerrar galeria |
| Cruceta Izq / Der o `L` / `R` | Cambiar color | - |
| Cruceta Arr / Abj o `ZL` / `ZR` | Cambiar grosor | Navegar lista (`Arr`/`Abj`) |
| `A` | Guardar pintura en SD | Cargar pintura seleccionada |
| `B` | Deshacer ultimo trazo | Volver al lienzo |
| `X` | Abrir / cerrar galeria | Volver al lienzo |
| `Y` | Alternar Pincel / Borrador | - |
| `SELECT` | Limpiar lienzo | - |
| `START` | Salir al Homebrew Launcher | Salir al Homebrew Launcher |

## Donde se guardan las pinturas

Los dibujos se guardan como imagenes **BMP de 24 bits sin compresion** (`320 x 208`) compatibles con Windows, macOS, Linux y moviles en:

```text
sd:/3ds/paintings/dibujo_001.bmp
```

## Como compilar (`.3dsx` y `.cia`)

### Opcion 1: Localmente con devkitPro (Windows/Linux/macOS)

Requiere **devkitPro** con el paquete `3ds-dev` (`devkitARM` + `libctru`). Para generar el `.cia` tambien necesitas **`bannertool`** y **`makerom`** en tu `PATH`.

1. Instala [devkitPro](https://devkitpro.org/wiki/Getting_Started) e incluye el grupo `3ds-dev`:
   ```bash
   dkp-pacman -S 3ds-dev
   ```
2. Abre la terminal de devkitPro (en Windows, **MSYS2**) en la carpeta del proyecto (`n3ds-paint`) y ejecuta:
   ```bash
   make        # Genera n3ds-paint.3dsx
   make cia    # Genera n3ds-paint.cia (requiere bannertool y makerom)
   ```

### Opcion 2: Sin instalar nada (GitHub Actions)

El repositorio incluye [.github/workflows/build.yml](.github/workflows/build.yml). Al subir el proyecto a GitHub y ejecutar el workflow, podras descargar directamente `n3ds-paint.3dsx` y `n3ds-paint.cia` desde la pestana **Actions -> Artifacts**.

## Como ejecutarlo / instalarlo en tu New 3DS

- **Instalar `.cia` directamente (FBI / Menu Home)**:
  1. Copia `n3ds-paint.cia` a `sd:/cias/n3ds-paint.cia` en la microSD de tu New 3DS (con Luma3DS CFW).
  2. Abre **FBI** -> `SD` -> `cias` -> `n3ds-paint.cia` -> **Install and delete CIA**.
  3. Aparecera el icono de **Pintura 3DS** directamente en el Menu Home.
- **Por tarjeta SD (Homebrew Launcher)**:
  1. Copia `n3ds-paint.3dsx` a `sd:/3ds/n3ds-paint/n3ds-paint.3dsx`.
  2. Abre el **Homebrew Launcher** en tu New 3DS y lanza **Pintura 3DS**.
- **Por red (`3dslink`)**:
  1. En el Homebrew Launcher pulsa `Y` para activar la recepcion por red.
  2. Desde tu PC ejecuta:
     ```bash
     3dslink n3ds-paint.3dsx
     ```
