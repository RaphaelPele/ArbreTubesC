/*
 * étudiants : Raphael Pelé ; Tancrède Papin
 */
//Pour compiler
//#if defined HAVE_CONFIG_H
#include "config.h"
//#endif

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <unistd.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <sys/ipc.h>
#include <fcntl.h>
#include <sys/sem.h>


#include "utils.h"
#include "myassert.h"

#include "client_master.h"
#include "master_worker.h"

/************************************************************************
 * Données persistantes d'un master
 ************************************************************************/
typedef struct
{
    // communication avec le client
    int tube_c_vers_m;
    int tube_m_vers_c;

    int client_order;
    // données internes
    
    // communication avec le premier worker (double tubes)
    int master_vers_racine;
    int racine_vers_master;
    // communication en provenance de tous les workers (un seul tube en lecture)
    int workers_vers_master;

    //id du sémaphore de précédence
    int semaId;

    //permet de savoir si l'arbre est vide
    bool isEmpty;
} Data;


/************************************************************************
 * Usage et analyse des arguments passés en ligne de commande
 ************************************************************************/
static void usage(const char *exeName, const char *message)
{
    fprintf(stderr, "usage : %s\n", exeName);
    if (message != NULL)
        fprintf(stderr, "message : %s\n", message);
    exit(EXIT_FAILURE);
}


/************************************************************************
 * initialisation complète
 ************************************************************************/
void init(Data *data)
{
    myassert(data != NULL, "il faut l'environnement d'exécution");
    

    //Initialisation de l'ordre du client
    data->client_order = CM_ORDER_NONE;

    //Initialisation de l'arbre des worker qui commence vide
    data->master_vers_racine = -1;
    data->racine_vers_master = -1;
    data->workers_vers_master = -1;
    data->isEmpty = true;
}


/************************************************************************
 * fin du master
 ************************************************************************/
void orderStop(Data *data)
{
    TRACE0("[master] ordre stop\n");
    myassert(data != NULL, "il faut l'environnement d'exécution");

    int ack, ret, order;

    if (data->isEmpty) {
        ack = CM_ANSWER_STOP_OK;
        ret = write(data->tube_m_vers_c, &ack, sizeof(int));
        myassert(ret != -1, "Erreur orderStop : l'accusé récéption n'a pas pu être envoyé au client");
    }
    else {
        order = MW_ORDER_STOP;
        ret = write(data->master_vers_racine, &order, sizeof(int));
        myassert(ret != -1, "Erreur orderStop : l'ordre d'arrêt n'a pas pu être envoyé");

        ret = wait(NULL);
        myassert(ret != -1, "Erreur orderStop : le wait(NULL) a échoué");

        ret = close(data->master_vers_racine);
        myassert(ret != -1, "Erreur orderStop : l'extremité n'a pas pu être fermée");

        ret = close(data->racine_vers_master);
        myassert(ret != -1, "Erreur orderStop : l'extremité n'a pas pu être fermée");

        ret = close(data->workers_vers_master);
        myassert(ret != -1, "Erreur orderStop : l'extremité n'a pas pu être fermée");

        ack = CM_ANSWER_STOP_OK;
        ret = write(data->tube_m_vers_c, &ack, sizeof(int));
        myassert(ret != -1, "Erreur orderStop : l'accusé récéption CM_ANSWER_STOP_OK n'a pas pu être envoyé");
    }
}


/************************************************************************
 * quel est la cardinalité de l'ensemble
 ************************************************************************/
void orderHowMany(Data *data)
{
    TRACE0("[master] ordre how many\n");
    myassert(data != NULL, "il faut l'environnement d'exécution");

    int ack, ret;

    if (data->isEmpty) {
        //Envoi de l'accusé récéption au client
        ack = CM_ANSWER_HOW_MANY_OK;
        ret = write(data->tube_m_vers_c, &ack, sizeof(int));
        myassert(ret != -1, "Erreur orderHowMany : l'accusé récéption n'a pas pu être envoyé au client");
        

        //Envoi des valeurs au client (val = 0 pour les deux)
        int nb = 0;
        ret = write(data->tube_m_vers_c, &nb, sizeof(int));
        myassert(ret != -1, "Erreur orderHowMany : la valeur n'a pas pu être envoyée au client");

        ret = write(data->tube_m_vers_c, &nb, sizeof(int));
        myassert(ret != -1, "Erreur orderHowMany : la valeur n'a pas pu être envoyée au client");

    }
    else {

        //Envoi de l'ordre au worker
        ack = MW_ORDER_HOW_MANY;
        ret = write(data->master_vers_racine, &ack, sizeof(int));
        myassert(ret != -1, "Erreur orderHowMany : l'accusé récéption n'a pas pu être envoyé");

        //Lecture de l'accusé récéption du worker
        ret = read(data->racine_vers_master, &ack, sizeof(int));
        myassert(ret != -1, "Erreur orderHowMany : l'accusé récéption n'a pas pu être lu");
        myassert(ack == MW_ANSWER_HOW_MANY, "Erreur orderHowMany : l'accusé récéption n'est pas la valeur attendue");


        int nbElem;
        int card;

        //Lecture du nombre d'éléments
        ret = read(data->racine_vers_master, &card, sizeof(int));
        myassert(ret != -1, "Erreur orderHowMany : la valeur n'a pas pu être lue");

        //Lecture du nombre d'éléments distincts
        ret = read(data->racine_vers_master, &nbElem, sizeof(int));
        myassert(ret != -1, "Erreur orderHowMany : la valeur n'a pas pu être lue");


        //Envoi de l'accusé récéption au client
        ack = CM_ANSWER_HOW_MANY_OK;
        ret = write(data->tube_m_vers_c, &ack, sizeof(int));
        myassert(ret != -1, "Erreur orderHowMany : l'accusé récéption n'a pas pu être envoyé au client");

        //Envoi du nombre d'éléments au client
        ret = write(data->tube_m_vers_c, &card, sizeof(int));
        myassert(ret != -1, "Erreur orderHowMany : la valeur n'a pas pu être envoyée au client");


        //Envoi du nombre d'éléments distincts au client
        ret = write(data->tube_m_vers_c, &nbElem, sizeof(int));
        myassert(ret != -1, "Erreur orderHowMany : la valeur n'a pas pu être envoyée au client");
    }
}


/************************************************************************
 * quel est la minimum de l'ensemble
 ************************************************************************/
void orderMinimum(Data *data)
{
    TRACE0("[master] ordre minimum\n");
    myassert(data != NULL, "il faut l'environnement d'exécution");

    if (data->isEmpty) {
        int ack = CM_ANSWER_MINIMUM_EMPTY;
        int ret = write(data->tube_m_vers_c, &ack, sizeof(int));
        myassert(ret != -1, "Erreur orderMinimum : l'accusé récéption arbre vide n'a pas pu être envoyé");
    }

    else {
        int order = MW_ORDER_MINIMUM;
        int ret = write(data->master_vers_racine, &order, sizeof(int));
        myassert(ret != -1, "Erreur orderMinimum : l'ordre n'a pas pu être envoyé");

        int ack;
        ret = read(data->workers_vers_master, &ack, sizeof(int));
        myassert(ret != -1, "Erreur orderMinimum : l'accusé récéption n'a pas pu être lu");
        myassert(ack == MW_ANSWER_MINIMUM, "Erreur orderMinimum : la valeur n'a pas pu être trouvée");

        float elt;
        ret = read(data->workers_vers_master, &elt, sizeof(float));
        myassert(ret != -1, "Erreur orderMinimum : la valeur n'a pas pu être récupérée");

        ack = CM_ANSWER_MINIMUM_OK;
        ret = write(data->tube_m_vers_c, &ack, sizeof(int));
        myassert(ret != -1, "Erreur orderMinimum : l'accusé récéption n'a pas pu être envoyé");

        ret = write(data->tube_m_vers_c, &elt, sizeof(float));
        myassert(ret != -1, "Erreur orderMinimum : l'accusé récéption n'a pas pu être envoyé");
    }

}


/************************************************************************
 * quel est la maximum de l'ensemble
 ************************************************************************/
void orderMaximum(Data *data)
{
    TRACE0("[master] ordre maximum\n");
    myassert(data != NULL, "il faut l'environnement d'exécution");

    if (data->isEmpty) {
        int ack = CM_ANSWER_MAXIMUM_EMPTY;
        int ret = write(data->tube_m_vers_c, &ack, sizeof(int));
        myassert(ret != -1, "Erreur orderMaximum : l'accusé récéption arbre vide n'a pas pu être envoyé");
    }

    else {
        int order = MW_ORDER_MAXIMUM;
        int ret = write(data->master_vers_racine, &order, sizeof(int));
        myassert(ret != -1, "Erreur orderMaximum : l'ordre n'a pas pu être envoyé");


        int ack;
        ret = read(data->workers_vers_master, &ack, sizeof(int));
        myassert(ret != -1, "Erreur orderMaximum : l'accusé récéption n'a pas pu être lu");
        myassert(ack == MW_ANSWER_MAXIMUM, "Erreur orderMaximum : la valeur n'a pas pu être trouvée");


        float elt;
        ret = read(data->workers_vers_master, &elt, sizeof(float));
        myassert(ret != -1, "Erreur orderMaximum : la valeur n'a pas pu être récupérée");


        ack = CM_ANSWER_MAXIMUM_OK;
        ret = write(data->tube_m_vers_c, &ack, sizeof(int));
        myassert(ret != -1, "Erreur orderMaximum : l'accusé récéption n'a pas pu être envoyé");


        ret = write(data->tube_m_vers_c, &elt, sizeof(float));
        myassert(ret != -1, "Erreur orderMaximum : l'accusé récéption n'a pas pu être envoyé");
    }
}


/************************************************************************
 * test d'existence
 ************************************************************************/
void orderExist(Data *data)
{
    TRACE0("[master] ordre existence\n");
    myassert(data != NULL, "il faut l'environnement d'exécution");

    //Lecture de l'élément à tester
    float elt;
    int ret = read(data->tube_c_vers_m, &elt, sizeof(float));
    myassert(ret != -1, "Erreur orderExist : la valeur envoyée par le client n'a pas pu être lue");


    if (data->isEmpty) {
        //Envoi de l'accusé récéption au client CM_ANSWER_EXIST_NO
        int ack = CM_ANSWER_EXIST_NO;
        ret = write(data->tube_m_vers_c, &ack, sizeof(int));
        myassert(ret != -1, "Erreur orderExist : la réponse n'a pas pu être envoyée");
    }
    else {
        //Envoi de l'accusé récéption aux workers MW_ANSWER_EXIST
        int order = MW_ORDER_EXIST;
        ret = write(data->master_vers_racine, &order, sizeof(int));
        myassert(ret != -1, "Erreur orderExist : l'ordre n'a pas pu être envoyé");

        //Envoi de la valeur aux workers
        ret = write(data->master_vers_racine, &elt, sizeof(float));
        myassert(ret != -1, "Erreur orderExist : l'element n'a pas pu être envoyée");

        //Lecture de la réponse du worker
        int ack;
        ret = read(data->workers_vers_master, &ack, sizeof(int));
        myassert(ret != -1, "Erreur orderExist : la réponse du worker n'a pas pu être lue");

        if (ack == MW_ANSWER_EXIST_NO) {
            //Envoi de l'accusé récéption au client CM_ANSWER_EXIST_NO
            ack = CM_ANSWER_EXIST_NO;
            ret = write(data->tube_m_vers_c, &ack, sizeof(int));
            myassert(ret != -1, "Erreur orderExist : la reponse n'a pas pu être envoyée");
        }
        else if (ack == MW_ANSWER_EXIST_YES) {

            
            //Lecture du nombre d'element présent
            int nb;
            ret = read(data->workers_vers_master, &nb, sizeof(int));
            myassert(ret != -1, "Erreur orderExist : le nombre n'a pas pu être lu");

            //Envoi de l'accusé réception CM_ANSWER_EXIST_YES
            ack = CM_ANSWER_EXIST_YES;
            ret = write(data->tube_m_vers_c, &ack, sizeof(int));
            myassert(ret != -1, "Erreur orderExist : la reponse n'a pas pu être envoyée");

            //Envoi du nombre d'élements
            ret = write(data->tube_m_vers_c, &nb, sizeof(int));
            myassert(ret != -1, "Erreur orderExist : le nombre n'a pas pu être envoyée");
        }
        else {
            //Dans le cas ou on récupère une valeur inconnue
            myassert(false, "Erreur orderExist : la réponse obtenue du worker est inconnue");
        }
    }

}

/************************************************************************
 * somme
 ************************************************************************/
void orderSum(Data *data)
{
    TRACE0("[master] ordre somme\n");
    myassert(data != NULL, "il faut l'environnement d'exécution");

    int ret, ack;

    if (data->isEmpty) {
        //Envoyé de l'accusé récéption au client
        ack = CM_ANSWER_SUM_OK;
        ret = write(data->tube_m_vers_c, &ack, sizeof(int));
        myassert(ret != -1, "Erreur orderSum : l'accusé récéption n'a pas pu être envoyé au client");

        //Envoyé de la valeur au client
        float result = 0.0f;
        ret = write(data->tube_m_vers_c, &result, sizeof(float));
        myassert(ret != -1, "Erreur orderSum : la réponse n'a pas pu être envoyée");
    }
    else {
        //Envoi de l'ordre au worker
        ack = MW_ORDER_SUM;
        ret = write(data->master_vers_racine, &ack, sizeof(int));
        myassert(ret != -1, "Erreur orderSum : l'ordre n'a pas pu être envoyé aux worker");

        //Lecture de l'accusé récéption du worker
        ret = read(data->racine_vers_master, &ack, sizeof(int));
        myassert(ret != -1, "Erreur orderSum : l'accusé récéption des workers n'a pas pu être lu");

        //Lecture du résultat
        float sum;
        ret = read(data->racine_vers_master, &sum, sizeof(float));
        myassert(ret != -1, "Erreur orderSum : la valeur n'a pas pu être lue");
        myassert(ack == MW_ANSWER_SUM, "Erreur orderSum : l'accusé récéption ne correspond pas");

        //Envoyé de l'accusé récéption au client
        ack = CM_ANSWER_SUM_OK;
        ret = write(data->tube_m_vers_c, &ack, sizeof(int));
        myassert(ret != -1, "Erreur orderSum : l'accusé récéption n'a pas pu être envoyé au client");

        //Envoyé de la valeur au client
        ret = write(data->tube_m_vers_c, &sum, sizeof(float));
        myassert(ret != -1, "Erreur orderSum : la valeur n'a pas pu être envoyée au client");
    }
}

/************************************************************************
 * insertion d'un élément
 ************************************************************************/


void orderInsertAux(Data *data, float elt){
int ret;
    
    int pid = -1;

    if (data->isEmpty) {
        int RvM[2]; //file descriptor -> racine vers master
        int MvR[2]; //file descriptor -> master vers racine
        int WvM[2]; //file descriptor -> worker vers master


        //Ouverture des trois pipe de communications
        int temp1 = pipe(RvM);
        myassert(temp1 != -1, "Erreur orderInsert : pipe racine vers master");
        data->racine_vers_master = RvM[0];

        int temp2 = pipe(MvR);
        myassert(temp2 != -1, "Erreur orderInsert : pipe master vers racine");
        data->master_vers_racine = MvR[1];

        int temp3 = pipe(WvM);
        myassert(temp3 != -1, "Erreur orderInsert : pipe worker vers master");
        data->workers_vers_master = WvM[0];

        pid = fork();
        myassert(pid != -1, "Erreur orderInsert : creation du fork");

        if (pid == 0) { //on est dans le fils
            ret = close(MvR[1]); //on laisse la lecture ouverte
            myassert(ret != -1, "Erreur orderInsert : fermeture lecture");
            ret = close(RvM[0]); //on laisse l'ecriture ouverte
            myassert(ret != -1, "Erreur orderInsert : fermeture ecriture");

            //on ferme les communications avec le client
            ret = close(data->tube_c_vers_m);
            myassert(ret != -1, "Erreur orderInsert : fermeture du tube client vers master");
        
            ret = close(data->tube_m_vers_c);
            myassert(ret != -1, "Erreur orderInsert : fermeture du tube master vers client");

            //fermeture de la lecture master vers workers
            ret = close(WvM[0]);
            myassert(ret != -1, "Erreur orderInsert : fermeture du tube master vers workers");

            int fils_vers_pere = RvM[1]; // le fils ÉCRIT vers son père 
            int pere_vers_fils = MvR[0]; // le fils LIT depuis son père 
            int worker_vers_master = WvM[1]; // le worker ÉCRIT vers le master 

            char fils_vers_pereS[32], pere_vers_filsS[32], worker_vers_masterS[32], eltS[32];


            //Transformation des descripteurs en string
            sprintf(fils_vers_pereS, "%d", fils_vers_pere);
            sprintf(pere_vers_filsS, "%d", pere_vers_fils);
            sprintf(worker_vers_masterS, "%d", worker_vers_master);
            sprintf(eltS, "%.9g", elt);

            char* arguments[] = {"worker", eltS, pere_vers_filsS, fils_vers_pereS, worker_vers_masterS, NULL}; //Ordre des arguments lus par worker
            ret = execv(arguments[0], arguments);

            myassert(ret != -1, "Erreur orderInsert : execution de worker");
        }

        else {
            //Fermeture des extremités utilisés par le worker avec le execv
            ret = close(MvR[0]);
            myassert(ret != -1, "Erreur orderInsert : fermeture de l'extremité");

            ret = close(RvM[1]);
            myassert(ret != -1, "Erreur orderInsert : fermeture de l'extremité");

            ret = close(WvM[1]);
            myassert(ret != -1, "Erreur orderInsert : fermeture de l'extremité");

            data->isEmpty = false;
        }
    }

    else {
            int insert_order = MW_ORDER_INSERT;
            ret = write(data->master_vers_racine, &insert_order, sizeof(int));
            myassert(ret != -1, "Erreur orderInsert : MW_ORDER_INSERT");

            ret = write(data->master_vers_racine, &elt, sizeof(float));
            myassert(ret != -1, "Erreur orderInsert : envoi de l'element");
    }


}


void orderInsert(Data *data)
{
    TRACE0("[master] ordre insertion\n");
    myassert(data != NULL, "il faut l'environnement d'exécution");

    float elt;

    //Lecture de l'element a ajouter
    int ret = read(data->tube_c_vers_m, &elt, sizeof(float));
    myassert(ret != -1, "Erreur orderInsert : recuperation de l'element");
    
    //Fonction gerant l'insertion de l'element
    orderInsertAux(data, elt);

    //Recepection de l'accusé reception
    int ack;
    ret = read(data->workers_vers_master, &ack, sizeof(int));
    myassert(ret != -1, "Erreur orderInsert : l'accusé récéption n'a pas pu être lu");
    myassert(ack == MW_ANSWER_INSERT, "Erreur orderInsert : l'element n'a pas été ajouté");


    //Envoi du succes de l'ajout au client
    int success = CM_ANSWER_INSERT_OK;
    ret = write(data->tube_m_vers_c, &success, sizeof(int));
    myassert(ret != -1, "Erreur orderInsert : l'accusé récéption n' pas pu être envoyé au client");
    
}


/************************************************************************
 * insertion d'un tableau d'éléments
 ************************************************************************/
void orderInsertMany(Data *data)
{
    TRACE0("[master] ordre insertion tableau\n");
    myassert(data != NULL, "il faut l'environnement d'exécution");

    int nbVal;
    float *vals;

    //Lecture du nombre de valeurs à ajouter
    int ret = read(data->tube_c_vers_m, &nbVal, sizeof(int));
    myassert(ret == (int) sizeof(int), "Erreur orderInsertMany : lecture du nombre de valeurs");

    vals = malloc(sizeof(float) * nbVal);
    myassert(vals != NULL, "Erreur orderInsertMany : le tableau n'a pas pu être alloué");

    //Lecture des valeurs envoyées une par une par le client
    for (int i = 0; i < nbVal; i++) {
        ret = read(data->tube_c_vers_m, &vals[i], sizeof(float));
        myassert(ret == (int) sizeof(float), "Erreur orderInsertMany : lecture d'une valeur");
    }

    for (int i = 0; i < nbVal; i++) {
        orderInsertAux(data, vals[i]);

        //Réception de l'accusé pour chaque valeur ajoutée
        int ack;
        ret = read(data->workers_vers_master, &ack, sizeof(int));
        myassert(ret != -1, "Erreur orderInsertMany : l'accusé réception n'a pas pu être lu");
        myassert(ack == MW_ANSWER_INSERT, "Erreur orderInsertMany : l'élément n'a pas été ajouté");
    }

    //Envoi du succès de l'ajout au client
    int success = CM_ANSWER_INSERT_MANY_OK;
    ret = write(data->tube_m_vers_c, &success, sizeof(int));
    myassert(ret != -1, "Erreur orderInsertMany : l'accusé réception n'a pas pu être envoyé au client");

    free(vals);
}


/************************************************************************
 * affichage ordonné
 ************************************************************************/
void orderPrint(Data *data)
{
    TRACE0("[master] ordre affichage\n");
    myassert(data != NULL, "il faut l'environnement d'exécution");

    //TODO
    // - traiter le cas ensemble vide (pas de premier worker)
    // - envoyer au premier worker ordre print (cf. master_worker.h)
    // - recevoir accusé de réception venant du premier worker (cf. master_worker.h)
    //   note : ce sont les workers qui font les affichages
    // - envoyer l'accusé de réception au client (cf. client_master.h)
    //END TODO

    //Ensemble vide : rien à afficher, on répond directement
    if (data->isEmpty) {
        int ack = CM_ANSWER_PRINT_OK;
        int ret = write(data->tube_m_vers_c, &ack, sizeof(int));
        myassert(ret != -1, "Erreur orderPrint : accusé non envoyé au client");
        return;
    }

    //Ordre au premier worker
    int order = MW_ORDER_PRINT;
    int ret = write(data->master_vers_racine, &order, sizeof(int));
    myassert(ret != -1, "Erreur orderPrint : ordre non envoyé au worker racine");

    //Accusé du worker racine (il arrive par racine_vers_master)
    int ack;
    ret = read(data->racine_vers_master, &ack, sizeof(int));
    myassert(ret != -1, "Erreur orderPrint : accusé non lu");
    myassert(ack == MW_ANSWER_PRINT, "Erreur orderPrint : accusé incorrect");

    //Accusé envoyé au client
    ack = CM_ANSWER_PRINT_OK;
    ret = write(data->tube_m_vers_c, &ack, sizeof(int));
    myassert(ret != -1, "Erreur orderPrint : accusé non envoyé au client");
}

/************************************************************************
 * boucle principale de communication avec le client
 ************************************************************************/
void loop(Data *data)
{
    bool end = false;

    init(data);

    while (! end)
    {
        //Ouverture lecture
        (data->tube_c_vers_m) = openTubeRdOnly(NAME_PIPE_CLIENT_TO_MASTER);

        //Ouverture ecriture
        (data->tube_m_vers_c) = openTubeWrOnly(NAME_PIPE_MASTER_TO_CLIENT);
        
        int order = CM_ORDER_STOP;   
        int ret = read(data->tube_c_vers_m, &order, sizeof(int)); //Lecture de l'ordre
        myassert(ret != -1, "Erreur loop : mauvaise lecture de l'ordre");

        switch(order)
        {
          case CM_ORDER_STOP:
            orderStop(data);
            end = true;
            break;
          case CM_ORDER_HOW_MANY:
            orderHowMany(data);
            break;
          case CM_ORDER_MINIMUM:
            orderMinimum(data);
            break;
          case CM_ORDER_MAXIMUM:
            orderMaximum(data);
            break;
          case CM_ORDER_EXIST:
            orderExist(data);
            break;
          case CM_ORDER_SUM:
            orderSum(data);
            break;
          case CM_ORDER_INSERT:
            orderInsert(data);
            break;
          case CM_ORDER_INSERT_MANY:
            orderInsertMany(data);
            break;
          case CM_ORDER_PRINT:
            orderPrint(data);
            break;
          default:
            myassert(false, "ordre inconnu");
            exit(EXIT_FAILURE);
            break;
        }


        //Fermeture des tubes
        closeTube(data->tube_c_vers_m);
        closeTube(data->tube_m_vers_c);

        //Gestion semaphore précédence avec client
        semaPrendre(data->semaId);


        TRACE0("[master] fin ordre\n");
    }
}


/************************************************************************
 * Fonction principale
 ************************************************************************/

//TODO N'hésitez pas à faire des fonctions annexes ; si les fonctions main
//TODO et loop pouvaient être "courtes", ce serait bien

int main(int argc, char * argv[])
{
    if (argc != 1)
        usage(argv[0], NULL);

    TRACE0("[master] début\n");

    Data data;

    // - création des sémaphores

    //creation du mutex pour les clients
    int mutex = creerSemMutex();

    //creation du semaphore de precedence et ajout dans data
    data.semaId = creerSemPrecedence();

    //Initalisation des tubes master - client
    creerTube(NAME_PIPE_CLIENT_TO_MASTER);
    creerTube(NAME_PIPE_MASTER_TO_CLIENT);
    

    //boucle des ordres
    loop(&data);

    //Fermeture des tubes
    unlinkTube(NAME_PIPE_CLIENT_TO_MASTER);
    unlinkTube(NAME_PIPE_MASTER_TO_CLIENT);

    //Suppresion des semaphores
    delMutex(mutex);
    delPrecedence(data.semaId);


    TRACE0("[master] terminaison\n");
    return EXIT_SUCCESS;
}
