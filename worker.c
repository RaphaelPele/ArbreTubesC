/*
 * étudiants : prénom-nom1, prénom-nom2
 */

#if defined HAVE_CONFIG_H
#include "config.h"
#endif

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

#include "utils.h"
#include "myassert.h"

#include "master_worker.h"


/************************************************************************
 * Données persistantes d'un worker
 ************************************************************************/
typedef struct
{
    // données internes (valeur de l'élément, cardinalité)
    int cardinalite;
    float elt;
    // communication avec le père (2 tubes) et avec le master (1 tube en écriture)
    int worker_vers_pere;
    int pere_vers_worker;
    int worker_vers_master;
    // communication avec le fils gauche s'il existe (2 tubes)
    int worker_vers_filsgauche;
    int filsgauche_vers_worker;
    // communication avec le fils droit s'il existe (2 tubes)
    int worker_vers_filsdroit;
    int filsdroit_vers_worker;

    bool filsGauche;
    bool filsDroit;

} Data;


/************************************************************************
 * Usage et analyse des arguments passés en ligne de commande
 ************************************************************************/
static void usage(const char *exeName, const char *message)
{
    fprintf(stderr, "usage : %s <elt> <fdIn> <fdOut> <fdToMaster>\n", exeName);
    fprintf(stderr, "   <elt> : élément géré par le worker\n");
    fprintf(stderr, "   <fdIn> : canal d'entrée (en provenance du père)\n");
    fprintf(stderr, "   <fdOut> : canal de sortie (vers le père)\n");
    fprintf(stderr, "   <fdToMaster> : canal de sortie directement vers le master\n");
    if (message != NULL)
        fprintf(stderr, "message : %s\n", message);
    exit(EXIT_FAILURE);
}

static void parseArgs(int argc, char * argv[], Data *data)
{
    myassert(data != NULL, "il faut l'environnement d'exécution");

    if (argc != 5)
        usage(argv[0], "Nombre d'arguments incorrect");

    //TODO initialisation data
    data->cardinalite = 1;

    data->filsDroit = false;
    data->filsGauche = false;

    data->worker_vers_filsgauche = -1;
    data->filsgauche_vers_worker = -1;

    data->worker_vers_filsdroit = -1;
    data->filsdroit_vers_worker = -1;
    

    data->elt = strtof(argv[1], NULL);
    data->pere_vers_worker = strtol(argv[2], NULL, 10);
    data->worker_vers_pere = strtol(argv[3], NULL, 10);
    data->worker_vers_master = strtol(argv[4], NULL, 10);
    // printf("%g %d %d %d\n", data->elt, data->pere_vers_worker, data->worker_vers_pere, data->worker_vers_master);
}


/************************************************************************
 * Stop 
 ************************************************************************/
void stopAction(Data *data)
{
    TRACE3("    [worker (%d, %d) {%g}] : ordre stop\n", getpid(), getppid(), data->elt /*TODO élément*/);
    myassert(data != NULL, "il faut l'environnement d'exécution");

    int order = MW_ORDER_STOP;

    //Envoi de l'ordre au fils droit
    if (data->filsDroit) {
        int ret = write(data->worker_vers_filsdroit, &order, sizeof(int));
        myassert(ret != -1, "Erreur stopAction : l'ordre n'a pas pu être envoyé");
        
        ret = wait(NULL);
        myassert(ret != -1, "Erreur stopAction : wait fils droit");

        closeTube(data->filsdroit_vers_worker);
        closeTube(data->worker_vers_filsdroit);

    }    
    //Envoi de l'ordre au fils gauche
    if (data->filsGauche) {
        int ret = write(data->worker_vers_filsgauche, &order, sizeof(int));
        myassert(ret != -1, "Erreur stopAction : l'ordre n'a pas pu être envoyé");

        ret = wait(NULL);
        myassert(ret != -1, "Erreur stopAction : wait fils gauche");

        closeTube(data->filsgauche_vers_worker);
        closeTube(data->worker_vers_filsgauche);
    }

    //Si il n'a pas de fils, ne rien faire car loop s'occupe de l'arret
}


/************************************************************************
 * Combien d'éléments
 ************************************************************************/
static void howManyAction(Data *data)
{
    TRACE3("    [worker (%d, %d) {%g}] : ordre how many\n", getpid(), getppid(), data->elt);
    myassert(data != NULL, "il faut l'environnement d'exécution");

    int card = data->cardinalite;
    int nbElem = 1;

    int nbElemDroit = 0;
    int cardDroit = 0;

    int nbElemGauche = 0;
    int cardGauche = 0;

    if (data->filsGauche) {
        int order = MW_ORDER_HOW_MANY;
        int ret = write(data->worker_vers_filsgauche, &order, sizeof(int));
        myassert(ret != -1, "Erreru howManyAction : envoi de l'ordre");

        int ack;
        ret = read(data->filsgauche_vers_worker, &ack, sizeof(int));
        myassert(ret != -1, "Erreur howManyAction : lecture de l'accusé récéption impossible");
        myassert(ack == MW_ANSWER_HOW_MANY, "Erreur howManyAction : accusé récéption incoherent");

        ret = read(data->filsgauche_vers_worker, &cardGauche, sizeof(int));
        myassert(ret != -1, "Erreur howManyAction : lecture du nombre de la cardinalité gauche");

        ret = read(data->filsgauche_vers_worker, &nbElemGauche, sizeof(int));
        myassert(ret != -1, "Erreur howManyAction : lecture du nombre d'éléments gauche");
    }

    if (data->filsDroit) {
        int order = MW_ORDER_HOW_MANY;
        int ret = write(data->worker_vers_filsdroit, &order, sizeof(int));
        myassert(ret != -1, "Erreru howManyAction : envoi de l'ordre");

        int ack;
        ret = read(data->filsdroit_vers_worker, &ack, sizeof(int));
        myassert(ret != -1, "Erreur howManyAction : lecture de l'accusé récéption impossible");
        myassert(ack == MW_ANSWER_HOW_MANY, "Erreur howManyAction : accusé récéption incoherent");

        ret = read(data->filsdroit_vers_worker, &cardDroit, sizeof(int));
        myassert(ret != -1, "Erreur howManyAction : lecture du nombre de la cardinalité droit");

        ret = read(data->filsdroit_vers_worker, &nbElemDroit, sizeof(int));
        myassert(ret != -1, "Erreur howManyAction : lecture du nombre d'éléments droit");

    }

    nbElem += nbElemDroit + nbElemGauche;
    card += cardDroit + cardGauche;

    int order = MW_ANSWER_HOW_MANY;
    int ret = write(data->worker_vers_pere, &order, sizeof(int));
    myassert(ret != -1, "Erreur howManyAction : impossible d'enevoyer l'accusé reception au pere");

    ret = write(data->worker_vers_pere, &card, sizeof(int));
    myassert(ret != -1, "Erreur howManyAction : impossible d'envoyer la cardinalité au pere");

    ret = write(data->worker_vers_pere, &nbElem, sizeof(int));
    myassert(ret != -1, "Erreur howManyAction : impossible d'envoyer le nbre d'éléments au pere");

}


/************************************************************************
 * Minimum
 ************************************************************************/
static void minimumAction(Data *data)
{
    TRACE3("    [worker (%d, %d) {%g}] : ordre minimum\n", getpid(), getppid(), data->elt /*TODO élément*/);
    myassert(data != NULL, "il faut l'environnement d'exécution");

    if (!data->filsGauche) {
        int ack = MW_ANSWER_MINIMUM;
        int ret = write(data->worker_vers_master, &ack, sizeof(int));
        myassert(ret != -1, "Erreur minimumAction : impossible d'envoyer l'accusé récéption");

        ret = write(data->worker_vers_master, &data->elt, sizeof(float));
        myassert(ret != -1, "Erreur minimumAction : impossible d'envoyer l'élement au master");
    }
    else {
        int order = MW_ORDER_MINIMUM;
        int ret = write(data->worker_vers_filsgauche, &order, sizeof(int));
        myassert(ret != -1, "Erreur minimumAction : impossible d'envoyer l'ordre");
    }
}


/************************************************************************
 * Maximum
 ************************************************************************/
static void maximumAction(Data *data)
{
    TRACE3("    [worker (%d, %d) {%g}] : ordre maximum\n", getpid(), getppid(), data->elt /*TODO élément*/);
    myassert(data != NULL, "il faut l'environnement d'exécution");

    if (!data->filsDroit) {
        int ack = MW_ANSWER_MAXIMUM;
        int ret = write(data->worker_vers_master, &ack, sizeof(int));
        myassert(ret != -1, "Erreur maximumAction : impossible d'envoyer l'accusé récéption");

        ret = write(data->worker_vers_master, &data->elt, sizeof(float));
        myassert(ret != -1, "Erreur maximumAction : impossible d'envoyer l'élement au master");
    }
    else {
        int order = MW_ORDER_MAXIMUM;
        int ret = write(data->worker_vers_filsdroit, &order, sizeof(int));
        myassert(ret != -1, "Erreur maximumAction : impossible d'envoyer l'ordre");
    }
}


/************************************************************************
 * Existence
 ************************************************************************/
static void existAction(Data *data)
{
    TRACE3("    [worker (%d, %d) {%g}] : ordre exist\n", getpid(), getppid(), data->elt /*TODO élément*/);
    myassert(data != NULL, "il faut l'environnement d'exécution");

    float eltTest;
    int ret = read(data->pere_vers_worker, &eltTest, sizeof(float));
    myassert(ret != -1, "Erreur existAction : impossible de lire la valeur");

    //Cas où le worker est l'element recherché
    if (eltTest == data->elt) {
        int ack = MW_ANSWER_EXIST_YES;
        ret = write(data->worker_vers_master, &ack, sizeof(int));
        myassert(ret != -1, "Erreur existAction : impossible d'envoyer l'accusé récéption au master");

        ret = write(data->worker_vers_master, &data->cardinalite, sizeof(int));
        myassert(ret != -1, "Erreur existAction : impossible d'envoyer la cardinalité au master");
    }

    //Cas ou l'element du worker est plus grand que l'element recherché et il n'y a pas de fils gauche : l'element n'existe pas 
    else if (eltTest < data->elt && !data->filsGauche) {
        int ack = MW_ANSWER_EXIST_NO;
        ret = write(data->worker_vers_master, &ack, sizeof(int));
        myassert(ret != -1, "Erreur existAction : impossible d'envoyer l'accusé récéption au master");
    }

    //Cas ou l'element du worker est plus petit que l'element recherché et il n'y a pas de fils droit : l'element n'existe pas 
    else if (eltTest > data->elt && !data->filsDroit) {
        int ack = MW_ANSWER_EXIST_NO;
        ret = write(data->worker_vers_master, &ack, sizeof(int));
        myassert(ret != -1, "Erreur existAction : impossible d'envoyer l'accusé récéption au master");
    }

    //Cas ou l'element du worker est plus grand que l'element recherché : on envoie l'ordre et la valeur au fils gauche 
    else if (eltTest < data->elt) {
        int order = MW_ORDER_EXIST;
        ret = write(data->worker_vers_filsgauche, &order, sizeof(int));
        myassert(ret != -1, "Erreur existAction : impossible d'envoyer l'ordre au fils gauche");

        ret = write(data->worker_vers_filsgauche, &eltTest, sizeof(float));
        myassert(ret != -1, "Erreur existAction : impossible d'envoyer l'element au fils gauche");
    }
    //Cas ou l'element du worker est plus petit que l'element recherché : on envoie l'ordre et la valeur au fils droit 
    else {
        int order = MW_ORDER_EXIST;
        ret = write(data->worker_vers_filsdroit, &order, sizeof(int));
        myassert(ret != -1, "Erreur existAction : impossible d'envoyer l'ordre au fils droit");

        ret = write(data->worker_vers_filsdroit, &eltTest, sizeof(float));
        myassert(ret != -1, "Erreur existAction : impossible d'envoyer l'element au fils droit");
    }
}


/************************************************************************
 * Somme
 ************************************************************************/
static void sumAction(Data *data)
{
    TRACE3("    [worker (%d, %d) {%g}] : ordre sum\n", getpid(), getppid(), data->elt /*TODO élément*/);
    myassert(data != NULL, "il faut l'environnement d'exécution");

    float val = data->elt * data->cardinalite;
    float valGauche = 0.0f;
    float valDroit = 0.0f;

    if (data->filsGauche) {
        int order = MW_ORDER_SUM;
        int ret = write(data->worker_vers_filsgauche, &order, sizeof(int));
        myassert(ret != -1, "Erreur sumAction:  impossible d'envoyer l'ordre au fils gauche");

        int ack = MW_ANSWER_SUM;
        ret = read(data->filsgauche_vers_worker, &ack, sizeof(int));
        myassert(ret != -1, "Erreur sumAction : impossible de lire l'accusé reception du fils gauche");
        myassert(ack == MW_ANSWER_SUM, "Erreur sumAction : l'accusé récéption est incohérent");

        ret = read(data->filsgauche_vers_worker, &valGauche, sizeof(float));
        myassert(ret != -1, "Erreur sumAction : la valeur du fils gauche n'a pas pu être lue");

    }
    if (data->filsDroit) {
        int order = MW_ORDER_SUM;
        int ret = write(data->worker_vers_filsdroit, &order, sizeof(int));
        myassert(ret != -1, "Erreur sumAction:  impossible d'envoyer l'ordre au fils droit");

        int ack = MW_ANSWER_SUM;
        ret = read(data->filsdroit_vers_worker, &ack, sizeof(int));
        myassert(ret != -1, "Erreur sumAction : impossible de lire l'accusé reception du fils droit");
        myassert(ack == MW_ANSWER_SUM, "Erreur sumAction : l'accusé récéption est incohérent");

        ret = read(data->filsdroit_vers_worker, &valDroit, sizeof(float));
        myassert(ret != -1, "Erreur sumAction : la valeur du fils droit n'a pas pu être lue");
    }

    val += valDroit + valGauche;

    int ack = MW_ANSWER_SUM;
    int ret = write(data->worker_vers_pere, &ack, sizeof(int));
    myassert(ret != -1, "Erreur sumAction : impossible d'envoyé l'accusé récéption au père");

    ret = write(data->worker_vers_pere, &val, sizeof(float));
    myassert(ret != -1, "Erreur sumAction : impossible d'nevoyer la valeur au père");
    //TODO
    // - traiter les cas où les fils n'existent pas
    // - pour chaque fils
    //       . envoyer ordre sum (cf. master_worker.h)
    //       . recevoir accusé de réception (cf. master_worker.h)
    //       . recevoir résultat (somme du fils) venant du fils
    // - envoyer l'accusé de réception au père (cf. master_worker.h)
    // - envoyer le résultat (le cumul des deux quantités + la valeur locale) au père
    //END TODO
}


/************************************************************************
 * Insertion d'un nouvel élément
 ************************************************************************/
static void insertAction(Data *data)
{
    TRACE3("    [worker (%d, %d) {%g}] : ordre insert\n", getpid(), getppid(), 3.14 /*TODO élément*/);
    myassert(data != NULL, "il faut l'environnement d'exécution");

    //TODO
    // - recevoir l'élément à insérer en provenance du père
    // - si élément courant == élément à tester
    //       . incrémenter la cardinalité courante
    //       . envoyer au master l'accusé de réception (cf. master_worker.h)
    // - sinon si (elt à tester < elt courant) et (pas de fils gauche)
    //       . créer un worker à gauche avec l'élément reçu du client
    //       . note : c'est ce worker qui enverra l'accusé de réception au master
    // - sinon si (elt à tester > elt courant) et (pas de fils droit)
    //       . créer un worker à droite avec l'élément reçu du client
    //       . note : c'est ce worker qui enverra l'accusé de réception au master
    // - sinon si (elt à insérer < elt courant)
    //       . envoyer au worker gauche ordre insert (cf. master_worker.h)
    //       . envoyer au worker gauche élément à insérer
    //       . note : c'est un des descendants qui enverra l'accusé de réception au master
    // - sinon (donc elt à insérer > elt courant)
    //       . envoyer au worker droit ordre insert (cf. master_worker.h)
    //       . envoyer au worker droit élément à insérer
    //       . note : c'est un des descendants qui enverra l'accusé de réception au master
    //END TODO
}


/************************************************************************
 * Affichage
 ************************************************************************/
static void printAction(Data *data)
{
    TRACE3("    [worker (%d, %d) {%g}] : ordre print\n", getpid(), getppid(), 3.14 /*TODO élément*/);
    myassert(data != NULL, "il faut l'environnement d'exécution");

    //TODO
    // - si le fils gauche existe
    //       . envoyer ordre print (cf. master_worker.h)
    //       . recevoir accusé de réception (cf. master_worker.h)
    // - afficher l'élément courant avec sa cardinalité
    // - si le fils droit existe
    //       . envoyer ordre print (cf. master_worker.h)
    //       . recevoir accusé de réception (cf. master_worker.h)
    // - envoyer l'accusé de réception au père (cf. master_worker.h)
    //END TODO
}


/************************************************************************
 * Boucle principale de traitement
 ************************************************************************/
void loop(Data *data)
{
    bool end = false;

    while (!end)
    {
        int order = MW_ORDER_STOP;   //TODO pour que ça ne boucle pas, mais recevoir l'ordre du père

        //Lecture de l'ordre
        int ret = read(data->pere_vers_worker, &order, sizeof(int));
        myassert(ret != -1, "Erreur loop : impossible de lire l'ordre");

        switch(order)
        {
          case MW_ORDER_STOP:
            stopAction(data);
            end = true;
            break;
          case MW_ORDER_HOW_MANY:
            howManyAction(data);
            break;
          case MW_ORDER_MINIMUM:
            minimumAction(data);
            break;
          case MW_ORDER_MAXIMUM:
            maximumAction(data);
            break;
          case MW_ORDER_EXIST:
            existAction(data);
            break;
          case MW_ORDER_SUM:
            sumAction(data);
            break;
          case MW_ORDER_INSERT:
            insertAction(data);
            break;
          case MW_ORDER_PRINT:
            printAction(data);
            break;
          default:
            myassert(false, "ordre inconnu");
            exit(EXIT_FAILURE);
            break;
        }

        TRACE3("    [worker (%d, %d) {%g}] : fin ordre\n", getpid(), getppid(), 3.14 /*TODO élément*/);
    }
}


/************************************************************************
 * Programme principal
 ************************************************************************/

int main(int argc, char * argv[])
{
    Data data;
    parseArgs(argc, argv, &data);
    TRACE3("    [worker (%d, %d) {%g}] : début worker\n", getpid(), getppid(), 3.14 /*TODO élément*/);

    //TODO envoyer au master l'accusé de réception d'insertion (cf. master_worker.h)
    //TODO note : en effet si je suis créé c'est qu'on vient d'insérer un élément : moi

    loop(&data);

    //TODO libérer les ressources : fermer les tubes, ...

    TRACE3("    [worker (%d, %d) {%g}] : fin worker\n", getpid(), getppid(), 3.14 /*TODO élément*/);
    return EXIT_SUCCESS;
}
