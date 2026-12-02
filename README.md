# Calculator de buzunar – STM32F429I-DISCO

Calculator de buzunar realizat pe placa **STM32F429I-DISCO** (STM32F429ZI, Cortex-M4 @ 180 MHz), cu afișaj LCD,
touchscreen, tastatură matricială 4×4 și ștergere prin scuturare.

Proiect pentru disciplina **Microcontrolere – arhitecturi și programare**,
Universitatea „Ștefan cel Mare” din Suceava, FIESC.

**Echipa Master Slave** – Valach Dumitru Cornel, Calancea Daniel – grupa 3133A

## Funcționalități

- Expresii de până la 20 de caractere, cu `+ - * /`, paranteze, minus unar și punct zecimal
- Evaluare cu prioritatea operatorilor (algoritmul Shunting-Yard)
- Rezultat cu până la 3 zecimale, plus valoarea în hexazecimal (16 biți) și binar (8 biți)
- Erori semnalate pe ecran și prin LED-ul roșu; un rezultat valid aprinde LED-ul verde
- Introducerea tastelor prin **touchscreen** sau prin **tastatura matricială 4×4**, în paralel
- **Scuturarea plăcii** golește calculatorul (cu giroscopul L3GD20 / I3G4250D de pe placă)
- **Fereastră de pornire** de 5 s, cu sigla USV, echipa și membrii ei, afișată la pornire și după reset
- Butonul USER inserează ultimul rezultat (Ans); fiecare calcul e trimis pe UART (9600 bps, prin ST-LINK VCP)

## Conectarea tastaturii 4×4

| Tastatură | Pin | | Tastatură | Pin |
|---|---|---|---|---|
| Rândul 1 | PE2 | | Coloana 1 | PG2 |
| Rândul 2 | PE3 | | Coloana 2 | PG3 |
| Rândul 3 | PE4 | | Coloana 3 | PD4 |
| Rândul 4 | PE5 | | Coloana 4 | PD5 |

Nu sunt necesare rezistențe externe: rândurile sunt open-drain, iar coloanele au pull-up intern.
Pinii se pot schimba din `Inc/keypad.h`.

| Tasta | Normal | Cu SHIFT (`*` apăsat înainte) |
|---|---|---|
| A / B / C / D | `+` / `-` / `*` / `/` | Ans / `-` / `*` / `/` |
| `#` | `=` | `C` (ștergere totală) |
| 1 / 2 / 3 | 1 / 2 / 3 | `(` / `)` / `<` (șterge un caracter) |
| 0 | 0 | `.` |
| `*` | activează SHIFT | anulează SHIFT |

## Structura codului (`Calculator_STM32/`)

| Fișier | Rol |
|---|---|
| `Src/main.c` | inițializare, bucla principală, tratarea tastelor și a scuturării |
| `Src/calc_logic.c` | expresia și evaluatorul (independent de hardware) |
| `Src/calc_ui.c` | desenarea ecranului și citirea touchscreen-ului |
| `Src/keypad.c` | scanarea tastaturii 4×4, debouncing, SHIFT |
| `Src/shake.c` | citirea giroscopului prin SPI5 și detecția scuturării |
| `Src/splash.c`, `Src/usv_logo.c` | fereastra de pornire și emblema USV |

## Compilare

1. Deschide folderul `Calculator_STM32` (cel cu fișierul `.project`) în **STM32CubeIDE** (*File → Open Projects from File System*).
2. *Project → Build Project*.
3. Conectează placa prin USB și rulează cu *Run → Debug As → STM32 C/C++ Application*.
