# Analog Motor Position Mirroring

**Analog Motor Position Mirroring** is an analog control system designed to replicate the angular position of a reference potentiometer using a DC motor. It implements state-space feedback control through pole placement and a full-order state observer, built entirely with operational amplifiers and discrete electronic components.

The system estimates motor velocity from position feedback, eliminating the need for a tachometer. Its architecture integrates analog computation, signal conditioning, and a complementary transistor power stage to achieve precise position tracking.

The project explores analog control theory, state estimation, operational amplifier circuits, and electromechanical system integration.


## Demo



https://github.com/user-attachments/assets/da0d11a5-55cb-4439-9fe5-2a8cf299db27



<table>
  <tr>
    <th align="center">Schematic Render</th>
    <th align="center">PCB 3D Render</th>
    <th align="center">Top Copper</th>
  </tr>
  <tr>
    <td align="center">
      <img src="design/Servo/exports/PCB_schematic.png" width="280" alt="KiCad schematic">
    </td>
    <td align="center">
      <img src="design/Servo/exports/PCB_3D.png" width="280" alt="KiCad PCB 3D render">
    </td>
    <td align="center">
      <img src="design/Servo/exports/PCB_top.svg" width="280" alt="Top copper routing">
    </td>
  </tr>
</table>

## Directory structure

```

├── code
│   └── Encoder
│       ├── Core
│       │   ├── Inc
│       │   │   ├── main.h
│       │   │   ├── stm32h5xx_hal_conf.h
│       │   │   └── stm32h5xx_it.h
│       │   └── Src
│       │       ├── main.c
│       │       ├── stm32h5xx_hal_msp.c
│       │       ├── stm32h5xx_it.c
│       │       ├── syscalls.c
│       │       ├── sysmem.c
│       │       └── system_stm32h5xx.c
│       ├── Encoder.ioc
│       ├── README.md
├── design
│   ├── KicadLib
│   │   └── STM32-Pill
│   └── Servo
│       ├── exports
│       ├── logfile
│       ├── README.md
│       ├── Servo.kicad_pcb
│       ├── Servo.kicad_pro
│       ├── Servo.kicad_sch
├── README.md
└── sim
    └── ControlII.txt
```
- `Output_SE.kicad_sch` / `.kicad_pcb` / `.kicad_pro` — KiCad design for single-ended output
- `Output_Diff.kicad_sch` / `.kicad_pcb` / `.kicad_pro` — KiCad design for differential output
- `Xport.py` — Python script for exporting KiCad files to images and PDFs



## Credit
Built as coursework with 
- [Das Reyes (DasReyxr)](https://github.com/DasReyxr) 
- [Kevin Lara (Gyonyu)](https://github.com/Gyonyu) 
- [Iker Garcia (IKGB105)](https://github.com/IKGB105)


## Template
```
mkdir code design doc scripts sim src
```

```
tree >> README.md
```
