#ifndef PERSIST_H
#define PERSIST_H

/*
 * Pastrarea starii calculatorului dupa reset, in SRAM-ul de backup (BKPSRAM).
 *
 * STM32F429 are 4 KB de SRAM in domeniul de backup, la adresa 0x40024000.
 * Spre deosebire de SRAM-ul obisnuit, acesta NU este initializat de codul de
 * pornire si isi pastreaza continutul la RESET cat timp exista alimentare
 * (pe VDD sau pe VBAT). Pe placa Discovery, VBAT este alimentat din aceeasi
 * sursa ca VDD, deci datele raman dupa RESET, dar se pierd cand placa este
 * deconectata de la USB.
 *
 * Integritatea datelor este verificata cu unitatea CRC hardware (CRC-32,
 * polinomul 0x04C11DB7), calculata pe cuvinte de 32 de biti.
 *
 * Se salveaza: ultimul rezultat (Ans), memoria M, istoricul, modul de lucru,
 * unitatea pentru unghiuri, baza si dimensiunea cuvantului din modul PRG.
 */

int  persist_init(void);    /* activeaza BKPSRAM; 1 = s-a restaurat o stare valida */
void persist_save(void);    /* scrie starea curenta (apelata dupa fiecare modificare) */
void persist_erase(void);   /* invalideaza datele salvate */

#endif
