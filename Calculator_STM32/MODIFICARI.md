# Calculator STM32 – funcții adăugate

## 1. Trei moduri de lucru (tasta MODE)

| Mod | Ce face |
|---|---|
| **STD** | ca versiunea inițială + `%`, `sqrt`, `x^2`, memorie (MR, M+, M-, MC), Ans, istoric |
| **SCI** | `sin cos tan`, `asin acos atan`, `ln log`, `^` (putere), `x!`, `pi`, `e`, `EXP` (ex. `1.5E-3`), grade/radiani (DRG) |
| **PRG** | numere întregi în **DEC / HEX / BIN** (BASE), cuvânt de **8 / 16 / 32 biți** cu semn (WORD), `AND OR XOR NOT MOD << >>` |

Alte schimbări în evaluator:
- rezultatul are 10 cifre semnificative, iar numerele foarte mari sau foarte mici se afișează în **notație științifică** (`1.606938E+60`), deci limita de ±999 999 nu mai există;
- **înmulțire implicită**: `2pi`, `3(4+1)`, `(1+2)(3+4)`, `2sin(30)`;
- minus unar corect în orice poziție: `2*-(3)` = -6 (versiunea veche dădea -3), `-2^2` = -4;
- parantezele rămase deschise se închid automat la `=` (ex. `sin(30` = 0.5);
- erori separate: sintaxă, împărțire la zero, domeniu (`sqrt(-1)`, `ln(0)`, `tan(90°)`), depășire.

## 2. Ecranul tactil

Grila are acum 5 × 6 butoane de 48 × 40 px. În SCI și PRG, tasta **SHIFT** afișează un al doilea strat de butoane (ca pe tastatura fizică). Butoanele care nu au sens în modul sau baza curentă sunt afișate stinse (de ex. `2`–`9` în BIN).

Bara de sus arată modul, DEG/RAD sau baza și cuvântul, `M` dacă memoria e folosită, `HIST` și `SHIFT`.

## 3. Tastatura fizică 4×4

| Tasta | Normal | SHIFT (STD / SCI) | SHIFT (PRG) |
|---|---|---|---|
| 1 / 2 / 3 | 1 / 2 / 3 | `(` / `)` / DEL | idem |
| 4 / 5 / 6 | 4 / 5 / 6 | MODE / MR / M+ | idem |
| 7 / 8 / 9 | 7 / 8 / 9 | HIST / `^` / `sqrt` | HIST / WORD / MOD |
| 0 | 0 | `.` | – |
| A / B / C / D | + / - / * / / | Ans / M- / MC / DRG | Ans / M- / MC / BASE |
| # | = | AC | AC |
| * | SHIFT | anulează SHIFT | idem |

SHIFT de pe tastatură și SHIFT de pe ecran sunt aceeași stare.

## 4. Istoric (ultimele 10 calcule) răsfoit prin înclinare

- **HIST** deschide istoricul (cel mai recent calcul).
- **Înclină placa** ~30° și readu-o: un pas înapoi; în sens opus: un pas înainte. Merge pe axa X sau Y a giroscopului.
- Tastele **8** / **2** fac același lucru.
- **=** încarcă expresia în editor (și trece în modul ei), **DEL** șterge intrarea, **AC** sau **HIST** închide, orice altă tastă închide și lucrează normal.
- Cât timp istoricul e deschis, **scuturarea este dezactivată**, ca rotirile de răsfoire să nu fie luate drept scuturare.

Parametrii (în `shake.h`): `TILT_ANGLE_DEG` (25°), `TILT_DEADBAND_DPS` (30 °/s), `TILT_REARM_DEG`, `TILT_REST_MS`. Dacă pe placă sensul iese invers, se schimbă `TILT_SIGN_X` / `TILT_SIGN_Y` în `-1`.

## 5. Memoria rămâne după reset

`persist.c` salvează în **SRAM-ul de backup** (4 KB, adresa 0x40024000) ultimul rezultat (Ans), memoria M, istoricul, modul, DEG/RAD, baza și cuvântul. Salvarea se face după fiecare modificare, iar datele sunt verificate la pornire cu **unitatea CRC hardware**, apoi validate câmp cu câmp.

- Datele rămân după **RESET**. Pe placa Discovery VBAT e alimentat din aceeași sursă ca VDD, deci se pierd la deconectarea USB.
- Dacă ții apăsat **butonul USER (albastru) în timpul RESET-ului**, datele salvate se șterg.
- **AC** și scuturarea golesc doar expresia; Ans, M și istoricul rămân, ca la un calculator obișnuit.

## 6. Fișiere

| Fișier | Modificare |
|---|---|
| `Src/calc_logic.c`, `Inc/calc_logic.h` | rescris: moduri, funcții, PRG, memorie, istoric, formatare, stare salvabilă |
| `Src/calc_ui.c`, `Inc/calc_ui.h` | rescris: grilă 5×6, layout pe mod + SHIFT, bară de stare, font adaptiv |
| `Src/persist.c`, `Inc/persist.h` | **nou**: BKPSRAM + CRC hardware |
| `Src/shake.c`, `Inc/shake.h` | adăugat detectorul de înclinare și `motion_poll()` |
| `Src/keypad.c`, `Inc/keypad.h` | funcții noi pe SHIFT, `keypad_set_shift()` |
| `Src/main.c` | doar secțiunile USER CODE |
| `Tests/test_calc.c`, `Tests/test_motion.c` | **nou**: teste pe PC (152 + 10, toate trec) |

Testele se rulează pe PC (nu fac parte din build-ul pentru placă):

```
cd Tests
gcc -std=gnu11 -I../Inc test_calc.c ../Src/calc_logic.c -lm -o test_calc && ./test_calc
gcc -std=gnu11 -DSHAKE_PC_TEST -I../Inc test_motion.c ../Src/shake.c -lm -o test_motion && ./test_motion
```
