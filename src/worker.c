/*
 * étudiants : Raphael Pelé ; Tancrède Papin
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
    TRACE3("    [worker (%d, %d) {%g}] : ordre stop\n", getpid(), getppid(), data->elt);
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

    //declaration des variables de calculs

    //valeur du worker
    float val = data->elt * data->cardinalite;

    //valeur renvoyée par le fils gauche
    float valGauche = 0.0f;
    //valeur renvoyée par le fils droit
    float valDroit = 0.0f;


    //si worker a un fils gauche, on lui envoi l'ordre de calcul, on recupere la valeur et on l'inscrit dans valGauche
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
    //si worker a un fils droit, on lui envoi l'ordre de calcul, on recupere la valeur et on l'inscrit dans valDroit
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

    //la valeur du worker et de tous ses fils
    val += valDroit + valGauche;

    //on envoi l'accusé reception au pere
    int ack = MW_ANSWER_SUM;
    int ret = write(data->worker_vers_pere, &ack, sizeof(int));
    myassert(ret != -1, "Erreur sumAction : impossible d'envoyé l'accusé récéption au père");

    //on envoi la valeur au pere
    ret = write(data->worker_vers_pere, &val, sizeof(float));
    myassert(ret != -1, "Erreur sumAction : impossible d'nevoyer la valeur au père");
}


/************************************************************************
 * Insertion d'un nouvel élément
 ************************************************************************/
static void insertAction(Data *data)
{
    TRACE3("    [worker (%d, %d) {%g}] : ordre insert\n", getpid(), getppid(), data->elt);
    myassert(data != NULL, "il faut l'environnement d'exécution");

    float eltToInsert;
    int ret = read(data->pere_vers_worker, &eltToInsert, sizeof(float));
    myassert(ret != -1, "Erreur insertAction : la valeur a inserer n'a pas pu être lue");

    pid_t pid = -1;

    //L'element est egal a celui du worker : on envoie l'accusé récéption et on increment data->cardinalite
    if (eltToInsert == data->elt) {
        data->cardinalite++;
        int ack = MW_ANSWER_INSERT;
        ret = write(data->worker_vers_master, &ack, sizeof(int));
        myassert(ret != -1, "Erreur insertAction : l'accusé récéption n'a pas pu être envoyé au worker");
    }


    //L'element est inferieur et il n'y a pas de fils gauche : un cree un nouveau fils
    else if (eltToInsert < data->elt && !data->filsGauche) {
        int p_v_f[2], f_v_p[2];

        int ret = pipe(p_v_f);
        myassert(ret != -1, "Erreur insertAction : inpossible de creer le pipe");

        ret= pipe(f_v_p);
        myassert(ret != -1, "Erreur insertAction : inpossible de creer le pipe");

        pid = fork();


        //On entre dans le fils
        if (pid == 0) {
            //Fermeture des extrémités des nouveaux tubes
            closeTube(p_v_f[1]); // ecriture pere -> fils 
            closeTube(f_v_p[0]); // lecture fils -> père 

            // Fermeture des tubes entre le pere et le grand-pere
            closeTube(data->pere_vers_worker);
            closeTube(data->worker_vers_pere);

            // Fermeture des tubes vers le frere droit s'il existe deja
            if (data->filsDroit) {
                closeTube(data->worker_vers_filsdroit);
                closeTube(data->filsdroit_vers_worker);
            }

            execWorker(eltToInsert, p_v_f[0], f_v_p[1], data->worker_vers_master);
        }

        //Uniquement pour le pere
        else {
            //Fermeture des extrémités utilisées par le nouveau fils gauche
            closeTube(p_v_f[0]); // lecture pere -> fils
            closeTube(f_v_p[1]); // écriture fils -> pere

            data->worker_vers_filsgauche = p_v_f[1];
            data->filsgauche_vers_worker = f_v_p[0];

            data->filsGauche = true;
        }

    }

    //Si l'element est superieur et qu'il n'y a pas de fils droit : on crée un nouveau fils
    else if (eltToInsert > data->elt && !data->filsDroit) {

        int p_v_f[2], f_v_p[2];

        int ret = pipe(p_v_f);
        myassert(ret != -1, "Erreur insertAction : inpossible de creer le pipe");

        ret= pipe(f_v_p);
        myassert(ret != -1, "Erreur insertAction : inpossible de creer le pipe");

        pid = fork();

        //On entre dans le fils
        if (pid == 0) {
            //Fermeture des extremites des nouveaux tubes
            closeTube(p_v_f[1]); //ecriture pere -> fils 
            closeTube(f_v_p[0]); //lecture fils -> pere 

            //Fermeture des tubes entre le pere et le grand-pere
            closeTube(data->pere_vers_worker);
            closeTube(data->worker_vers_pere);

            //Fermeture des tubes vers le frere gauche s'il existe deja
            if (data->filsGauche) {
                closeTube(data->worker_vers_filsgauche);
                closeTube(data->filsgauche_vers_worker);
            }

            //Le fils lance son worker
            execWorker(eltToInsert, p_v_f[0], f_v_p[1], data->worker_vers_master);

        }

        //Uniquement le pere
        else {
            //Fermeture des extremites utilisees par le nouveau fils droit
            closeTube(p_v_f[0]); // lecture pere -> fils
            closeTube(f_v_p[1]); // écriture fils -> pere
            
            data->worker_vers_filsdroit = p_v_f[1];
            data->filsdroit_vers_worker = f_v_p[0];

            data->filsDroit = true;

        }

    }

    //L'element a inserer est < à elt : on envoie l'ordre a son fils gauche 
    else if (eltToInsert < data->elt) {

        int order = MW_ORDER_INSERT;
        int ret = write(data->worker_vers_filsgauche, &order, sizeof(int));
        myassert(ret != -1, "Erreur insertAction : impossible d'envoyer l'accusé récéption");

        ret = write(data->worker_vers_filsgauche, &eltToInsert, sizeof(float));
        myassert(ret != -1, "Erreur insertAction : impossible d'envoyer la valeur à inserer");
    }
    //L'element a inserer est > à elt : on envoie l'ordre a son fils droit 
    else {
        int order = MW_ORDER_INSERT;
        int ret = write(data->worker_vers_filsdroit, &order, sizeof(int));
        myassert(ret != -1, "Erreur insertAction : impossible d'envoyer l'accusé récéption");

        ret = write(data->worker_vers_filsdroit, &eltToInsert, sizeof(float));
        myassert(ret != -1, "Erreur insertAction : impossible d'envoyer la valeur à inserer");
    }
}


/************************************************************************
 * Affichage
 ************************************************************************/
static void printAction(Data *data)
{
    TRACE3("    [worker (%d, %d) {%g}] : ordre print\n", getpid(), getppid(), data->elt /*TODO élément*/);
    myassert(data != NULL, "il faut l'environnement d'exécution");
    int order = MW_ORDER_PRINT;
    int ret;
    int ack = MW_ANSWER_PRINT;

    //On envoi l'ordre au fils gauche s'il existe
    if (data->filsGauche) {
        ret = write(data->worker_vers_filsgauche, &order, sizeof(int));
        myassert(ret != -1, "Erreur printAction : impossible d'envoyer l'ordre d'ecriture");

        ret = read(data->filsgauche_vers_worker, &ack, sizeof(int));
        myassert(ret != -1, "Erreur printAction : impossible de recuperer l'accusé de reception");
        myassert(ack == MW_ANSWER_PRINT, "Erreur printAction : accusé de récéption invalide");
    }
    //on affiche l'element et la cardinalité
    printf("(%f ; %d)\n", data->elt, data->cardinalite);

    //On envoi l'ordre au fils droit s'il existe
    if (data->filsDroit) {
        ret = write(data->worker_vers_filsdroit, &order, sizeof(int));
        myassert(ret != -1, "Erreur printAction : impossible d'envoyer l'ordre d'ecriture");

        ret = read(data->filsdroit_vers_worker, &ack, sizeof(int));
        myassert(ret != -1, "Erreur printAction : impossible de recuperer l'accusé de reception");
        myassert(ack == MW_ANSWER_PRINT, "Erreur printAction : accusé de récéption invalide");
    }

    //On envoi l'accusé récéption au père
    ret = write(data->worker_vers_pere, &ack, sizeof(int));
    myassert(ret != -1, "Erreur printAction : impossible d'ecrire l'accusé de reception");
}


/************************************************************************
 * Boucle principale de traitement
 ************************************************************************/
void loop(Data *data)
{
    bool end = false;

    while (!end)
    {
        int order = MW_ORDER_STOP;  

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

        TRACE3("    [worker (%d, %d) {%g}] : fin ordre\n", getpid(), getppid(), data->elt);
    }
}


/************************************************************************
 * Programme principal
 ************************************************************************/

int main(int argc, char * argv[])
{
    Data data;
    parseArgs(argc, argv, &data);
    TRACE3("    [worker (%d, %d) {%g}] : début worker\n", getpid(), getppid(), data.elt /*TODO élément*/);

    //TODO envoyer au master l'accusé de réception d'insertion (cf. master_worker.h)
    int ret;
    int ack = MW_ANSWER_INSERT;
    ret = write(data.worker_vers_master, &ack, sizeof(int));
    myassert(ret != -1, "Erreur main : impossible d'envoyer l'accusé reception au master");
    //TODO note : en effet si je suis créé c'est qu'on vient d'insérer un élément : moi

    loop(&data);

    //TODO libérer les ressources : fermer les tubes, ...
    //Libération des tubes restants (ceux des fils sont fermés par stopAction)
    closeTube(data.pere_vers_worker);
    closeTube(data.worker_vers_pere);
    closeTube(data.worker_vers_master);
    
    TRACE3("    [worker (%d, %d) {%g}] : fin worker\n", getpid(), getppid(), data.elt /*TODO élément*/);
    return EXIT_SUCCESS;
}
