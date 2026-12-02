#ifndef SPLASH_H
#define SPLASH_H

/*
 * Fereastra de pornire: sigla USV, numele echipei, membrii si grupa.
 * Se afiseaza o data, la pornire si dupa fiecare reset, timp de SPLASH_MS.
 */

#define SPLASH_MS  5000u

void splash_show(void);   /* blocanta: deseneaza fereastra si asteapta SPLASH_MS */

#endif
