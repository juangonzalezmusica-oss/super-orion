# Super Orion

Piano suave (estilo soft piano / sky keys) donde **cada tecla suena un poquito distinta**.

- **Tres capas**, cada una con su boton ON/OFF:
  - **A** fieltro y **B** cristal (sintetizadas), mezcladas con **BLEND**.
  - **C** piano real grabado (samples) con su **NIVEL**: cada tecla usa otra grabacion vecina,
    otra resonancia de cuerpo, otro filtro, otra afinacion y otro vaiven.
- **VARIA** (una por capa): cuanto se diferencia el timbre de una tecla a la siguiente.
  A 0 todas las teclas son la misma familia; a 100 cada tecla es casi un instrumento distinto.
- **ORION** (numero 1-99): otro reparto de timbres entre las teclas. Mismo numero = mismo sonido siempre.
- TONE, DECAY por capa, SPACE (reverb) y VOL. Pedal de sustain por MIDI (CC64).
- A y B sin samples: parciales inarmonicos, cuerdas dobles que baten, golpe de fieltro.

Samples de la capa C: Salamander Grand Piano (Alexander Holm, CC-BY 3.0). Ver samples/LEEME-licencia.txt.

VST3 + Audio Unit (macOS). Demo v0.1.

## Compilar en tu Mac
Ejecuta en la Terminal (una linea):

    bash <(curl -fsSL "https://raw.githubusercontent.com/juangonzalezmusica-oss/super-orion/main/installer/Compilar%20en%20mi%20Mac.command")

Despues, en Ableton: Settings > Plug-ins > Rescan. Aparece como instrumento "Super Orion".
