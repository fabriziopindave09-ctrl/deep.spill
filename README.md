# Deep Spill (VST3 / AU)

Knob SPILL: a 0 el audio esta limpio. Al subirlo, el vaso se inclina y se derrama
y el audio suena "bajo el agua" (lowpass 24 dB/oct hasta ~380 Hz + wobble de pitch).

## Compilar sin instalar nada (GitHub Actions)
1. Crea un repo en GitHub y sube esta carpeta (con la carpeta .github).
2. Pestana Actions > "Build plugin" > espera ~5-10 min.
3. Descarga el artifact DeepSpill-windows-latest.
4. Copia "Deep Spill.vst3" (carpeta) a C:\Program Files\Common Files\VST3
5. En FL Studio: Options > Manage plugins > Find installed plugins.

## Compilar local
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
(Windows: Visual Studio 2022; Mac: Xcode)

## Controles
SPILL (grande, centro): efecto bajo el agua + derrame.
Izquierda: DRY/WET, CHORUS (cantidad), RATE (velocidad del chorus).
Derecha: DELAY (tiempo), FEEDBACK, DLY MIX.
Doble click en una perilla = valor por defecto.

## Temas
Botones arriba: OG, DOUBLE CUP (violeta vibrante, segundo vaso, ladrillos lego que caen al subir SPILL)
y DARK MODE (liquido espacial, agujero negro que absorbe la pared). El tema se guarda con el proyecto.

## Segunda fila
FILTER y WOBBLE: cuanto aporta cada parte del efecto bajo el agua (se escalan con SPILL).
REVERB y SIZE: cantidad y tamano. OUTPUT: volumen final (-24 a +12 dB).

## Tema HARD
Liquido verde fluorescente. Perilla TRIGGER (comprime y satura suave; solo actua con este tema).
Al derramarse casi todo, explota; bajando SPILL de 60 se rearma.
