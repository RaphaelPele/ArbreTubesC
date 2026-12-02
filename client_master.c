/*
 * étudiants : Raphael Pele ; Tancrede Papin
 */

#define _XOPEN_SOURCE

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#if defined HAVE_CONFIG_H
#include "config.h"
#endif


#include "utils.h"
#include "myassert.h"

#include "client_master.h"
#include <sys/ipc.h>
#include <sys/sem.h>
#include <stdio.h>


int creerSemMutex() {
    //creation du mutex

    //creation de la cle
    key_t cle = ftok("client_master.h", PROJ_ID_MUTEX);
    myassert(cle != -1, "Erreur creerSemMutex : clé invalide");

    //creation du mutex
    int semMutex = semget(cle, 1, IPC_CREAT | IPC_EXCL | 0641);
    myassert(semMutex != -1, "Erreur main : creation du mutex impossible");

    //initialisation du mutex
    int ret = semctl(semMutex, 0, SETVAL, 1);
    myassert(ret != -1, "Erreur main : impossible SETVAL semaphore");

    return semMutex;
}



int creerSemPrecedence() {
    //creation de la cle
    key_t cle = ftok(SEMAPHORE_FTOK, PROJ_ID_PRECEDENCE);
    myassert(cle != -1, "Erreur creerSemMutex : clé invalide");

    //creation du semaphore
    int semPrecedence = semget(cle, 1, IPC_CREAT | IPC_EXCL | 0641);
    myassert(semPrecedence != -1, "Erreur main : creation du mutex impossible");

    //initialisation du semaphore
    int ret = semctl(semPrecedence, 0, SETVAL, 0);
    myassert(ret != -1, "Erreur main : impossible SETVAL semaphore");

    return semPrecedence;
}


int getSemMutex() {
    //creation du mutex

    //creation de la cle
    key_t cle = ftok(SEMAPHORE_FTOK, PROJ_ID_MUTEX);
    myassert(cle != -1, "Erreur getSemMutex : clé invalide");

    //creation du mutex
    int semMutex = semget(cle, 1, 0);
    myassert(semMutex != -1, "Erreur getSemMutex : recuperation du mutex impossible");

    return semMutex;
}

int getSemPrecedence() {

    //creation de la cle
    key_t cle = ftok(SEMAPHORE_FTOK, PROJ_ID_PRECEDENCE);
    myassert(cle != -1, "Erreur getSemPrecedence : clé invalide");

    //creation du mutex
    int semMutex = semget(cle, 1, 0);
    myassert(semMutex != -1, "Erreur getSemPrecedence : recuperation du semaphore impossible");

    return semMutex;
}

void delMutex(int semaphore) {
    int ret = semctl(semaphore, -1, IPC_RMID);
    myassert(ret != -1, "Erreur delMutex : impossible de supprimer semMutex");
}

void delPrecedence(int semaphore) {
    int ret = semctl(semaphore, -1, IPC_RMID);
    myassert(ret != -1, "Erreur main : impossible de supprimer semMutex");
}

void creerTube(char* name){
    int ret = mkfifo(name, 0664);
    myassert(ret != -1, "Erreur main : tuyau non créé");

}


void unlinkTube(char *name) {
    int ret = unlink(name);
    myassert(ret != -1, "Erreur unlinkTube : impossible de detruire le tube");
}

void semaPrendre(int semaId) {
        struct sembuf op = {0, -1, 0};
        int ret = semop(semaId, &op, 1);
        myassert(ret != -1, "Erreur loop : operation sur le sémaphore échouée");
}

void semaVendre(int semaId) {
        struct sembuf op = {0, 1, 0};
        int ret = semop(semaId, &op, 1);
        myassert(ret != -1, "Erreur loop : operation sur le sémaphore échouée");
}


int openTubeRdOnly(char *name) {
    int ret = open(name, O_RDONLY);
    myassert(ret != -1, "Erreur loop : ouverture tube");
    
    return ret;
}

int openTubeWrOnly(char *name) {
    int ret = open(name, O_WRONLY);
    myassert(ret != -1, "Erreur loop : ouverture tube");
    
    return ret;
}

bool orderRequiresParameters(int order)
{
    switch (order) {
        case CM_ORDER_STOP:
        case CM_ORDER_MINIMUM:
        case CM_ORDER_MAXIMUM:
        case CM_ORDER_SUM:
        case CM_ORDER_PRINT:
        case CM_ORDER_HOW_MANY:
            return false;
        default:
            return true;
    }
}

//Renvoie true si la valeur de retour renvoie plusieurs informations
bool otherReturnedValue(int result){
    switch (result) {
        case CM_ANSWER_HOW_MANY_OK :
        case CM_ANSWER_MINIMUM_OK :
        case CM_ANSWER_MAXIMUM_OK :
        case CM_ANSWER_SUM_OK :

            return true;
        default:
            return false;
    }
}
