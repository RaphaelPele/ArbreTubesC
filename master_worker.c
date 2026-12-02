/*
 * étudiants : Raphael Pelé ; Tancrède Papin
 */

#if defined HAVE_CONFIG_H
#include "config.h"
#endif

//TODO include selon ce qu'il y a dans le .h

#include "utils.h"
#include "myassert.h"

#include "master_worker.h"
#include <stdio.h>

//TODO fonctions selon ce qu'il y a dans le .h

void execWorker(float elt, int fdIn, int fdOut, int fdToMaster){
    char eltS[32], fdInS[32], fdOutS[32], fdToMasterS[32];

    sprintf(eltS, "%f", elt);
    sprintf(fdInS, "%d", fdIn);
    sprintf(fdOutS, "%d", fdOut);
    sprintf(fdToMasterS, "%d", fdToMaster);

    char *arguments[] = {"./worker", eltS, fdInS, fdOutS, fdToMasterS, NULL};
    int ret = execv(arguments[0], arguments);
    myassert(ret != -1, "Erreur execWorker : execution de worker");
}
