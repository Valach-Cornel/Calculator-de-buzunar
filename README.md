# Calculator de buzunar – STM32F429I-DISCO

Calculator de buzunar realizat pe placa **STM32F429I-DISCO** (STM32F429ZI, Cortex-M4 @ 180 MHz), cu afișaj LCD,
touchscreen, tastatură matricială 4×4, gesturi cu giroscopul și memorie păstrată după reset.

Proiect pentru disciplina **Microcontrolere – arhitecturi și programare**,
Universitatea „Ștefan cel Mare” din Suceava, FIESC.

**Echipa Master Slave** – Valach Dumitru Cornel, Calancea Daniel – grupa 3133A

## Funcționalități

- **Trei moduri de lucru** (tasta MODE):
  - **STD** – `+ - * /`, paranteze, `%`, `sqrt`, `x^2`
  - **SCI** – `sin cos tan`, `asin acos atan`, `ln log`, `^`, `x!`, `pi`, `e`, `EXP`, grade/radiani
  - **PRG** – întregi pe 8/16/32 biți în DEC/HEX/BIN, `AND OR XOR NOT MOD << >>`
- Expresii de până la 30 de simboluri, evaluate cu algoritmul Shunting-Yard (prioritate, minus unar, putere asociativă la dreapta, înmulțire implicită: `2pi`, `3(4+1)`)
- Rezultat cu 10 cifre semnificative și notație științifică pentru numere foarte mari sau foarte mici, plus valoarea în hexazecimal și binar
- Erori separate (sintaxă, împărțire la zero, domeniu, depășire), semnalate pe ecran și prin LED-ul roșu; un rezultat valid aprinde LED-ul verde
- **Memorie** (M+, M−, MR, MC) și **istoric** al ultimelor 10 calcule, care se răsfoiește prin **înclinarea plăcii**
- **Scuturarea plăcii** golește expresia (giroscopul L3GD20 / I3G4250D de pe placă)
- Ans, memoria, istoricul și modul se **păstrează după reset** (SRAM de backup, verificat cu unitatea CRC hardware); butonul USER ținut apăsat în timpul resetului șterge datele salvate
- Taste de la **touchscreen** (grilă 5×6 cu strat SHIFT) și de la **tastatura 4×4**, în paralel
- **Fereastră de pornire** de 5 s, cu sigla USV, echipa și membrii ei
- Butonul USER inserează ultimul rezultat (Ans); fiecare calcul este trimis pe UART (9600 bps, prin ST-LINK VCP)

## Conectarea tastaturii 4×4

| Tastatură | Pin | | Tastatură | Pin |
|---|---|---|---|---|
| Rândul 1 | PE2 | | Coloana 1 | PG2 |
| Rândul 2 | PE3 | | Coloana 2 | PG3 |
| Rândul 3 | PE4 | | Coloana 3 | PD4 |
| Rândul 4 | PE5 | | Coloana 4 | PD5 |

Nu sunt necesare rezistențe externe: rândurile sunt open-drain, iar coloanele au pull-up intern.
Pinii se pot schimba din `Inc/keypad.h`.

| Tasta | Normal | Cu SHIFT (STD, SCI) | Cu SHIFT (PRG) |
|---|---|---|---|
| 1 / 2 / 3 | 1 / 2 / 3 | `(` / `)` / DEL | idem |
| 4 / 5 / 6 | 4 / 5 / 6 | MODE / MR / M+ | idem |
| 7 / 8 / 9 | 7 / 8 / 9 | HIST / `^` / `sqrt` | HIST / WORD / MOD |
| 0 | 0 | `.` | – |
| A / B / C / D | `+` / `-` / `*` / `/` | Ans / M− / MC / DRG | Ans / M− / MC / BASE |
| `#` | `=` | AC (golește expresia) | AC |
| `*` | activează SHIFT | anulează SHIFT | anulează SHIFT |

Funcțiile trigonometrice și cifrele A–F se introduc de pe ecranul tactil.
Cu istoricul deschis: 8 / 2 sau înclinarea plăcii = calculul anterior / următor, `=` îl încarcă, DEL îl șterge.

## Structura codului (`Calculator_STM32/`)

| Fișier | Rol |
|---|---|
| `Src/main.c` | inițializare, bucla principală, tratarea tastelor și a gesturilor, salvarea stării |
| `Src/calc_logic.c` | moduri, evaluator, formatare, memorie, istoric (independent de hardware) |
| `Src/calc_ui.c` | grila de butoane pe mod și strat SHIFT, bara de stare, citirea touchscreen-ului |
| `Src/keypad.c` | scanarea tastaturii 4×4, debouncing, SHIFT |
| `Src/shake.c` | citirea giroscopului prin SPI5, detecția scuturării și a înclinării |
| `Src/persist.c` | păstrarea stării în SRAM-ul de backup, verificare cu unitatea CRC |
| `Src/splash.c`, `Src/usv_logo.c` | fereastra de pornire și emblema USV |
| `Tests/` | teste pe PC pentru logică, tastatură și gesturi (nu fac parte din programul plăcii) |

Lista completă a modificărilor față de prima versiune se află în `Calculator_STM32/MODIFICARI.md`.

## Compilare

1. Deschide folderul `Calculator_STM32` (cel cu fișierul `.project`) în **STM32CubeIDE** (*File → Open Projects from File System*).
2. *Project → Build Project*.
3. Conectează placa prin USB și rulează cu *Run → Debug As → STM32 C/C++ Application*.

## Teste pe PC

```
cd Calculator_STM32/Tests
gcc -std=gnu11 -I../Inc test_calc.c ../Src/calc_logic.c -lm -o test_calc && ./test_calc
gcc -std=gnu11 -DSHAKE_PC_TEST -I../Inc test_motion.c ../Src/shake.c -lm -o test_motion && ./test_motion
gcc -std=gnu11 -Imock -I../Inc test_keypad.c ../Src/keypad.c ../Src/calc_logic.c -lm -o test_keypad && ./test_keypad
```
