# GCO Drums - Studio A v1.4.2

Un sampler de batería multimicrófono (VST3, AU, CLAP y Standalone) de GCO Studios, con mi batería SONOR Delite grabada en Metropolis Studios, Studio A.

Descarga: https://github.com/juangasco/StudioA-Drums/releases (ver [Instalación](#instalación)).

## Novedades de la 1.4.2
- La nota del canal master ("Main out only...") ahora va debajo del botón FX en vez de quedar tapada.

## La batería y los micrófonos

Grabada en Metropolis Studios, Studio A.

**Cuerpos**

| Cuerpo | Modelo | En el plugin |
|---|---|---|
| Bombo | Sonor Delite 22" | Kick (GM 35/36) |
| Redoblante | Sonor Protean 14" x 5.5" | Snare (GM 38), Rimshot (GM 40), Side Stick (GM 37) |
| Tom | Sonor Delite 10" | Tom 1 (GM 48/50) |
| Tom | Sonor Delite 12" | Tom 2 (GM 45/47) |
| Tom | Sonor Delite 14" | Tom 3 (GM 43) |
| Tom de piso | Gretsch Catalina 16" | Tom 4 (GM 41) |

**Micrófonos**

| Canal | Micrófono |
|---|---|
| Kick In | Shure Beta 91A |
| Kick Out | Neumann U 47 fet |
| Kick Port | AKG D112 |
| Snare Top | Shure SM57 |
| Snare Bot | Shure SM57 |
| Snare Side | Shure SM57 |
| Tom 1-4 | Sennheiser MD 421 |
| OH | Neumann TLM 170 |
| Room | OPA Alice (cardioide) |
| Room Far | Austrian Audio OC818 (figura en ocho) |

## Todo lo que trae esta versión

**Batería y ejecución**
- Kick, Snare, Rimshot, Side Stick y 4 toms, con capas de velocity y round robins al azar (nunca la misma toma dos veces seguidas). Dentro de cada capa el volumen varía levemente, así el paso entre capas es suave.
- Mapa de notas GM: 35/36 bombo, 37 side stick, 38 redoblante, 40 rimshot, 50/48 tom 1, 47/45 tom 2, 43 tom 3, 41 tom 4. Cualquier canal MIDI.
- Pads para tocar con el mouse (cuanto más arriba hacés clic, más fuerte el golpe). El MIDI que entra y los clics en los pads salen por la salida MIDI.
- Dos sets de samples: Normalized (más fuerte, mismo balance) y Original (los niveles grabados), que se eligen con el menú **Normalized / Original** al lado de **Samples folder...**.
- Todos los mics de un golpe arrancan en la misma muestra, así la fase entre mics cercanos, overheads y rooms es la misma que en la grabación.

**Mixer**
- 13 canales: Kick In, Kick Out, Kick Port, Snare Top, Snare Bot, Snare Side, Tom 1-4, más los compartidos OH, Room y Room Far.
- Cada canal tiene volumen, paneo, solo, mute, fase y selector de salida.
- Kick Bus y Snare Bus, cada uno con su fader, paneo, mute, solo, fase, EQ / compresor y salida.
- 34 salidas (17 pares estéreo): Main 1-2, después un par por canal en el orden del mixer (Kick In 3-4, Kick Out 5-6, ...) y al final los buses. Por defecto cada canal va al Main (o a su bus); elegí el par "Out" de un canal para mezclarlo en tu DAW.

**FX (en cada canal, los buses y el master)**
- EQ de 4 bandas (pasa altos, shelf grave, campana, shelf agudo, pasa bajos) con curva interactiva y analizador en tiempo real.
- Compresor: Clean, 1176, LA-2A, dbx 160 y GCO Bus (un modelo de mi Gyraf G-Comp), con medidor de reducción de ganancia.
- Transient designer (ataque / sustain) y Drive (Tape, Tube, Transistor, Hard Clip, Fuzz, Lo-Fi; oversampling 2x).
- Limitador en el master con ganancia de entrada, techo y release (lookahead de 1.5 ms).

**EDIT (cada canal de micrófono)**
- Samples: reemplazá cualquier sample del canal. Una grilla de capas de velocity x RR1-RR3 por cuerpo; hacé clic o soltá un archivo en un slot, la X o el clic derecho lo deja vacío, y con Cmd/Ctrl-clic o arrastrando copiás un slot a otro. Clear all vacía todos los slots y Reset all vuelve a poner los samples del plugin. Los slots vacíos se saltean, así ningún golpe queda mudo. Se guarda con la sesión y en los presets.
- Pitch: +/-12 semitonos por canal. Los OH y rooms siguen la afinación del mic cercano principal de cada cuerpo.
- Envolvente (ADSR) por mic, con Link kick mics / Link snare mics y Link OH & rooms (para cortar también las colas de los rooms).

**SEND (cada mic cercano)**
- Una perilla por cada mic de OH / room: cuánto suena ese cuerpo en ese mic. Los mics del bombo comparten un juego, los del redoblante otro (redoblante, side stick y rimshot) y cada tom tiene el suyo.

**Trigger**
- 6 entradas de trigger de audio (bombo, redoblante y 4 toms) para tocar la batería desde tus pistas: elección del cuerpo, gate open / close, tiempo de retrigger, dinámica, y Thru para escuchar la entrada misma. Mandá tus pistas de batería a las entradas side-chain / extra del plugin. Los golpes disparados salen por la salida MIDI. En Logic los instrumentos tienen una sola entrada side-chain, así que solo está disponible la entrada 1.

**Otros**
- Presets (guardar y cargar toda la mezcla), ventana redimensionable y la versión debajo del nombre del plugin.
- Con los samples normalizados el plugin suena fuerte: empezá con el fader master cerca de -12 dB.

## Instalación

Descargá los archivos de la página de [Releases](https://github.com/juangasco/StudioA-Drums/releases). Hay dos formas:

### Con el instalador (recomendado)

| Sistema | Archivo |
|---|---|
| macOS | `GCO-Drums-Studio-A-Installer-Mac.pkg` |
| Windows | `GCO-Drums-Studio-A-Installer-Windows.exe` |
| Linux | `GCO-Drums-Studio-A-Installer-Linux.run` |

El instalador pone los formatos del plugin en las carpetas estándar y los samples (los dos sets) en `Music/GCO Drums/Samples`, donde el plugin los encuentra solo. Elegí qué set suena con el menú **Normalized / Original** al lado de **Samples folder...** en el plugin.

Los instaladores no están firmados, así que la primera vez el sistema te avisa:

- **macOS**: si dice que no se puede abrir el instalador, andá a **Ajustes del Sistema > Privacidad y seguridad** y tocá **Abrir de todos modos** (en macOS más viejos, clic derecho en el .pkg y **Abrir**). Para instalar solo algunas partes, usá **Personalizar**.
- **Windows**: si SmartScreen dice "Windows protegió su PC", tocá **Más información > Ejecutar de todas formas**.
- **Linux**: ejecutalo desde una terminal: `chmod +x GCO-Drums-Studio-A-Installer-Linux.run && ./GCO-Drums-Studio-A-Installer-Linux.run`. Se instala para tu usuario (`~/.vst3`, `~/.clap`, `~/.local/bin`, y los samples en tu carpeta Música).

Después reiniciá tu DAW y volvé a escanear los plugins.

### Instalación manual (zip)

Descargá el zip del plugin para tu sistema (`GCO-Drums-Studio-A-Mac.zip`, `-Windows.zip` o `-Linux.zip`) y un zip de samples (ver [Samples](#samples)).

**macOS**: descomprimilo y copiá los plugins a las carpetas del sistema:

```
sudo mkdir -p /Library/Audio/Plug-Ins/VST3 /Library/Audio/Plug-Ins/Components /Library/Audio/Plug-Ins/CLAP
sudo cp -R "VST3/GCO Drums - Studio A.vst3" /Library/Audio/Plug-Ins/VST3/
sudo cp -R "AU/GCO Drums - Studio A.component" /Library/Audio/Plug-Ins/Components/
sudo cp -R "CLAP/GCO Drums - Studio A.clap" /Library/Audio/Plug-Ins/CLAP/
```

Los plugins no están firmados ni notarizados, así que macOS puede bloquearlos la primera vez. Para habilitarlos:

```
sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/GCO Drums - Studio A.vst3"
sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/Components/GCO Drums - Studio A.component"
sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/CLAP/GCO Drums - Studio A.clap"
```

**Windows**: copiá `GCO Drums - Studio A.vst3` a `C:\Program Files\Common Files\VST3` y `GCO Drums - Studio A.clap` a `C:\Program Files\Common Files\CLAP`.

**Linux**: descomprimilo y ejecutá `./install.sh` (instala los plugins para tu usuario), o copialos vos:

```
mkdir -p ~/.vst3 ~/.clap
cp -R "VST3/GCO Drums - Studio A.vst3" ~/.vst3/
cp -R "CLAP/GCO Drums - Studio A.clap" ~/.clap/
```

La app standalone es `Standalone/GCO Drums - Studio A` (si hace falta, hacela ejecutable con `chmod +x`).

## Samples

Los instaladores ya incluyen los samples. Para instalarlos a mano, bajá los zips de samples del [release v.1.4.0](https://github.com/juangasco/StudioA-Drums/releases/tag/v.1.4.0) (las versiones nuevas arman sus instaladores con esos). Son archivos WAV de 24 bits / 48 kHz, en dos sets con los mismos archivos:

- **Normalized** (`GCO-Drums-Studio-A-Samples-Normalized.zip`): una ganancia por micrófono para toda la librería, así el golpe más fuerte de cada mic queda en -1 dBFS. Se mantienen las capas de velocity y el balance de cada cuerpo en los overheads y rooms. Con este set el plugin suena más fuerte: empezá con el fader master cerca de -12 dB.
- **Original** (`GCO-Drums-Studio-A-Samples-Original.zip`): los niveles tal como se grabaron.

Descomprimí uno o los dos sets en la ubicación por defecto, donde el plugin los encuentra solo. Si están los dos, elegí cuál suena con el menú **Normalized / Original** al lado de **Samples folder...**. También podés elegir cualquier carpeta con **Samples folder...**.

- macOS: `~/Music/GCO Drums/Samples`
- Windows: `C:\Users\<tu usuario>\Music\GCO Drums\Samples`
- Linux: `~/Music/GCO Drums/Samples`

El plugin busca en la carpeta y sus subcarpetas archivos con el nombre `PREFIJO_MIC_V<capa>_RR<n>.wav`:

| Prefijo | Cuerpo |
|---|---|
| `KIK` | Bombo |
| `SNR` | Redoblante |
| `XSTK` | Side stick |
| `RIM` | Rimshot |
| `TOM1`...`TOM4` | Toms, de agudo a grave |

Nombres de mics: `KICK_IN`, `KICK_OUT`, `KICK_PORT`, `SN_TOP`, `SN_BOT`, `SN_SIDE`, `TOM_1`...`TOM_4`, `OH`, `ROOM_CLOSE`, `ROOM_FAR`. Las tomas o capas nuevas se cargan solas si siguen estos nombres.

## Historial de versiones

- **1.4.2**: la nota del canal master ahora va debajo del botón FX.
- **1.4.1**: **SEND** en cada mic cercano (cuánto suena el cuerpo en los mics OH, Room y Room Far). Nuevo orden de los canales: nombre, EDIT, FX, SEND, paneo, solo / mute / fase, fader, salida.
- **1.4.0**: el rimshot es un cuerpo aparte (GM 40, 3 round robins), con un medio pad debajo del side stick; el redoblante ahora tiene 5 capas de velocity. Los slots de samples vacíos se saltean, así ningún golpe queda mudo. Zips de samples nuevos (en el release v.1.4.0).
- **1.3.1**: los OH y rooms siguen la afinación de cada cuerpo. Links de envolvente: Link kick mics, Link snare mics y Link OH & rooms.
- **1.3.0**: la ventana **EDIT** por canal de micrófono (samples, pitch y envolvente juntos): reemplazar cualquier sample por capa de velocity y round robin, slots vacíos, Clear all / Reset all, copiar slots. Vuelve el **Thru** del trigger, con gate open y close. 34 salidas separadas activas por defecto. La versión aparece debajo del nombre del plugin.

## Licencia de los samples

Los samples se pueden usar libremente en tu música y tus producciones, también comerciales. La única condición: siempre que se pueda, mencioná que los usaste, por ejemplo *"Batería: GCO Drums - Studio A de GCO Studios"*. Ver [LICENSE-SAMPLES.md](https://github.com/juangasco/StudioA-Drums/blob/main/LICENSE-SAMPLES.md).
