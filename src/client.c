/*
 * étudiants : Raphael Pelé ; Tancrède Papin
 */

#if defined HAVE_CONFIG_H
#include "config.h"
#endif

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include <pthread.h>
#include <sys/types.h>
#include <unistd.h>
#include <sys/ipc.h>
#include <sys/sem.h>
#include "utils.h"
#include "myassert.h"
#include <fcntl.h>

#include "client_master.h"


/************************************************************************
 * chaines possibles pour le premier paramètre de la ligne de commande
 ************************************************************************/
#define TK_STOP        "stop"             // arrêter le master
#define TK_HOW_MANY    "howmany"          // combien d'éléments dans l'ensemble
#define TK_MINIMUM     "min"              // valeur minimale de l'ensemble
#define TK_MAXIMUM     "max"              // valeur maximale de l'ensemble
#define TK_EXIST       "exist"            // test d'existence d'un élément, et nombre d'exemplaires
#define TK_SUM         "sum"              // somme de tous les éléments
#define TK_INSERT      "insert"           // insertion d'un élément
#define TK_INSERT_MANY "insertmany"       // insertions de plusieurs éléments aléatoires
#define TK_PRINT       "print"            // debug : demande aux master/workers d'afficher les éléments
#define TK_LOCAL       "local"            // lancer un calcul local (sans master) en multi-thread


/************************************************************************
 * structure stockant les paramètres du client
 * - les infos pour communiquer avec le master
 * - les infos pour effectuer le travail (cf. ligne de commande)
 *   (note : une union permettrait d'optimiser la place mémoire)
 ************************************************************************/
typedef struct {
    // communication avec le master
    int tube_c_vers_m;
    int tube_m_vers_c;

    // infos pour le travail à faire (récupérées sur la ligne de commande)
    //Ordre : CM_ORDER_XXXXXX
    int order;     // ordre de l'utilisateur (cf. CM_ORDER_* dans client_master.h)

    //Paramètre de l'ordre
    float elt;     // pour CM_ORDER_EXIST, CM_ORDER_INSERT, CM_ORDER_LOCAL

    //Pour l'insertion de une à plusieurs valeurs
    int nb;        // pour CM_ORDER_INSERT_MANY, CM_ORDER_LOCAL
    float min;     // pour CM_ORDER_INSERT_MANY, CM_ORDER_LOCAL
    float max;     // pour CM_ORDER_INSERT_MANY, CM_ORDER_LOCAL

    //Calcul local
    int nbThreads; // pour CM_ORDER_LOCAL
} Data;


/************************************************************************
 * Usage
 ************************************************************************/
static void usage(const char *exeName, const char *message)
{
    fprintf(stderr, "usages : %s <ordre> [[[<param1>] [<param2>] ...]]\n", exeName);
    fprintf(stderr, "   $ %s " TK_STOP "\n", exeName);
    fprintf(stderr, "          arrêt master\n");
    fprintf(stderr, "   $ %s " TK_HOW_MANY "\n", exeName);
    fprintf(stderr, "          combien d'éléments dans l'ensemble\n");
    fprintf(stderr, "   $ %s " TK_MINIMUM "\n", exeName);
    fprintf(stderr, "          plus petite valeur de l'ensemble\n");
    fprintf(stderr, "   $ %s " TK_MAXIMUM "\n", exeName);
    fprintf(stderr, "          plus grande valeur de l'ensemble\n");
    fprintf(stderr, "   $ %s " TK_EXIST " <elt>\n", exeName);
    fprintf(stderr, "          l'élement <elt> est-il présent dans l'ensemble ?\n");
    fprintf(stderr, "   $ %s " TK_SUM "\n", exeName);
    fprintf(stderr, "           somme des éléments de l'ensemble\n");
    fprintf(stderr, "   $ %s " TK_INSERT " <elt>\n", exeName);
    fprintf(stderr, "          ajout de l'élement <elt> dans l'ensemble\n");
    fprintf(stderr, "   $ %s " TK_INSERT_MANY " <nb> <min> <max>\n", exeName);
    fprintf(stderr, "          ajout de <nb> élements (dans [<min>,<max>[) aléatoires dans l'ensemble\n");
    fprintf(stderr, "   $ %s " TK_PRINT "\n", exeName);
    fprintf(stderr, "          affichage trié (dans la console du master)\n");
    fprintf(stderr, "   $ %s " TK_LOCAL " <nbThreads> <elt> <nb> <min> <max>\n", exeName);
    fprintf(stderr, "          combien d'exemplaires de <elt> dans <nb> éléments (dans [<min>,<max>[)\n"
                    "          aléatoires avec <nbThreads> threads\n");

    if (message != NULL)
        fprintf(stderr, "message :\n    %s\n", message);

    exit(EXIT_FAILURE);
}


/************************************************************************
 * Analyse des arguments passés en ligne de commande
 ************************************************************************/
static void parseArgs(int argc, char * argv[], Data *data)
{
    data->order = CM_ORDER_NONE;

    if (argc == 1)
        usage(argv[0], "Il faut préciser une commande");

    // première vérification : la commande est-elle correcte ?
    if (strcmp(argv[1], TK_STOP) == 0)
        data->order = CM_ORDER_STOP;
    else if (strcmp(argv[1], TK_HOW_MANY) == 0)
        data->order = CM_ORDER_HOW_MANY;
    else if (strcmp(argv[1], TK_MINIMUM) == 0)
        data->order = CM_ORDER_MINIMUM;
    else if (strcmp(argv[1], TK_MAXIMUM) == 0)
        data->order = CM_ORDER_MAXIMUM;
    else if (strcmp(argv[1], TK_EXIST) == 0)
        data->order = CM_ORDER_EXIST;
    else if (strcmp(argv[1], TK_SUM) == 0)
        data->order = CM_ORDER_SUM;
    else if (strcmp(argv[1], TK_INSERT) == 0)
        data->order = CM_ORDER_INSERT;
    else if (strcmp(argv[1], TK_INSERT_MANY) == 0)
        data->order = CM_ORDER_INSERT_MANY;
    else if (strcmp(argv[1], TK_PRINT) == 0)
        data->order = CM_ORDER_PRINT;
    else if (strcmp(argv[1], TK_LOCAL) == 0)
        data->order = CM_ORDER_LOCAL;
    else
        usage(argv[0], "commande inconnue");

    // deuxième vérification : nombre de paramètres correct ?
    if ((data->order == CM_ORDER_STOP) && (argc != 2))
        usage(argv[0], TK_STOP " : il ne faut pas d'argument après la commande");
    if ((data->order == CM_ORDER_HOW_MANY) && (argc != 2))
        usage(argv[0], TK_HOW_MANY " : il ne faut pas d'argument après la commande");
    if ((data->order == CM_ORDER_MINIMUM) && (argc != 2))
        usage(argv[0], TK_MINIMUM " : il ne faut pas d'argument après la commande");
    if ((data->order == CM_ORDER_MAXIMUM) && (argc != 2))
        usage(argv[0], TK_MAXIMUM " : il ne faut pas d'argument après la commande");
    if ((data->order == CM_ORDER_EXIST) && (argc != 3))
        usage(argv[0], TK_EXIST " : il faut un et un seul argument après la commande");
    if ((data->order == CM_ORDER_SUM) && (argc != 2))
        usage(argv[0], TK_SUM " : il ne faut pas d'argument après la commande");
    if ((data->order == CM_ORDER_INSERT) && (argc != 3))
        usage(argv[0], TK_INSERT " : il faut un et un seul argument après la commande");
    if ((data->order == CM_ORDER_INSERT_MANY) && (argc != 5))
        usage(argv[0], TK_INSERT_MANY " : il faut 3 arguments après la commande");
    if ((data->order == CM_ORDER_PRINT) && (argc != 2))
        usage(argv[0], TK_PRINT " : il ne faut pas d'argument après la commande");
    if ((data->order == CM_ORDER_LOCAL) && (argc != 7))
        usage(argv[0], TK_LOCAL " : il faut 5 arguments après la commande");

    // extraction des arguments
    if (data->order == CM_ORDER_EXIST)
    {
        data->elt = strtof(argv[2], NULL);
    }
    else if (data->order == CM_ORDER_INSERT)
    {
        data->elt = strtof(argv[2], NULL);
    }
    else if (data->order == CM_ORDER_INSERT_MANY)
    {
        data->nb = strtol(argv[2], NULL, 10);
        data->min = strtof(argv[3], NULL);
        data->max = strtof(argv[4], NULL);
        if (data->nb < 1)
            usage(argv[0], TK_INSERT_MANY " : nb doit être strictement positif");
        if (!(data->max > data->min))
            usage(argv[0], TK_INSERT_MANY " : max doit être strictement supérieur à min");
    }
    else if (data->order == CM_ORDER_LOCAL)
    {
        data->nbThreads = strtol(argv[2], NULL, 10);
        data->elt = strtof(argv[3], NULL);
        data->nb = strtol(argv[4], NULL, 10);
        data->min = strtof(argv[5], NULL);
        data->max = strtof(argv[6], NULL);
        if (data->nbThreads < 1)
            usage(argv[0], TK_LOCAL " : nbThreads doit être strictement positif");
        if (data->nb < 1)
            usage(argv[0], TK_LOCAL " : nb doit être strictement positif");
        if (data->max <= data->min)
            usage(argv[0], TK_LOCAL " : max ne doit être strictement supérieur à min");
    }
}


/************************************************************************
 * Partie multi-thread
 ************************************************************************/
//TODO Une structure pour les arguments à passer à un thread (aucune variable globale autorisée)
struct t_param_threads {
    int *count; //Compteur commun à tout les threads
    pthread_mutex_t mutex_acces_count;
    float valeur; //Valeur à chercher

    int debut;//Portion du tableau que le thread doit traiter
    int fin;
    float* tableau;
};
//TODO
// Code commun à tous les threads
// Un thread s'occupe d'une portion du tableau et compte en interne le nombre de fois
// où l'élément recherché est présent dans cette portion. On ajoute alors,
// en section critique, ce nombre au compteur partagé par tous les threads.
// Le compteur partagé est la variable "result" de "lauchThreads".
// A vous de voir les paramètres nécessaires  (aucune variable globale autorisée)
//END TODO

void *support_thread(void *p){
    //Cast
    struct t_param_threads *param = (struct t_param_threads *)p;
    int counter = 0;
    for(int i = param->debut ; i < param->fin ; i ++){
        if((param->tableau)[i] == param->valeur){
            counter++;
        }
    }

    pthread_mutex_lock(&(param->mutex_acces_count));
    *(param->count) += counter;
    pthread_mutex_unlock(&(param->mutex_acces_count));

    return NULL;
}

void lauchThreads(const Data *data)
{   
    myassert(data->nbThreads <= data->nb, "Erreur launchThreads, la taille du tableau est inférieure au nombre de threads");
    //TODO déclarations nécessaires : mutex, ...
    int result = 0;
    float * tab = ut_generateTab(data->nb, data->min, data->max, 0);  // cf. utils.h
    pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

    //TODO lancement des threads
    //à l'aide de data->nbThreads
    pthread_t threads[data->nbThreads];
    struct t_param_threads params[data->nbThreads];
    int retThread;
    int taille_portion = data->nb/data->nbThreads;

    //Création des threads
    for (int i = 0; i < data->nbThreads; i++) {
        params[i].count = &result;
        params[i].mutex_acces_count = mutex;
        params[i].valeur = data->elt;
        params[i].tableau = tab;
        params[i].debut = i * taille_portion;
        params[i].fin = (i == data->nbThreads - 1) ? data->nb : (i + 1) * taille_portion;

        retThread = pthread_create(&threads[i], NULL, support_thread, &params[i]);
        myassert(retThread == 0, "Erreur launchThreads : création ratée");
    }


    //TODO attente de la fin des threads
    for(int i = 0 ; i < data->nbThreads ; i++){
        retThread = pthread_join(threads[i], NULL);
        myassert(retThread == 0, "Erreur launchThreads : attente de la fin du thread ratée");
    }

    // résultat (result a été rempli par les threads)
    // affichage du tableau si pas trop gros
    if (data->nb <= 20)
    {
        printf("[");
        for (int i = 0; i < data->nb; i++)
        {
            if (i != 0)
                printf(" ");
            printf("%g", tab[i]);
        }
        printf("]\n");
    }
    // recherche linéaire pour vérifier
    int nbVerif = 0;
    for (int i = 0; i < data->nb; i++)
    {
        if (tab[i] == data->elt)
            nbVerif ++;
    }
    printf("Elément %g présent %d fois (%d attendu)\n", data->elt, result, nbVerif);
    if (result == nbVerif)
        printf("=> ok ! le résultat calculé par les threads est correct\n");
    else
        printf("=> PB ! le résultat calculé par les threads est incorrect\n");

    //TODO libération des ressources    
    pthread_mutex_destroy(&mutex);
    free(tab);
}


/************************************************************************
 * Partie communication avec le master
 ************************************************************************/
// envoi des données au master
void sendData(const Data *data)
{
    //TODO
    // - envoi de l'ordre au master (cf. CM_ORDER_* dans client_master.h)
    // - envoi des paramètres supplémentaires au master (pour CM_ORDER_EXIST,
    //   CM_ORDER_INSERT et CM_ORDER_INSERT_MANY)
    //END TODO
    int retWrite;
    int tube = data->tube_c_vers_m;


    int order = data->order;

    //Ouverture du tube en écriture
    //écriture de l'instruction
    retWrite = write(tube, &order, sizeof(int));
    myassert(retWrite == sizeof(int), "Erreur écriture de l'ordre au master");

    if(orderRequiresParameters(order)){
        switch(order){
            //3 valeurs à envoyer
            case CM_ORDER_INSERT_MANY: {
                //Nombre de valeurs à insérer
                retWrite = write(tube, &(data->nb), sizeof(int));
                myassert(retWrite == sizeof(int), "Erreur écriture du nombre de valeurs au master");

                //Génération des valeurs côté client, dans [min, max[
                float *tab = ut_generateTab(data->nb, data->min, data->max, 0);

                //Envoi des valeurs une par une
                for (int i = 0; i < data->nb; i++) {
                    retWrite = write(tube, &tab[i], sizeof(float));
                    myassert(retWrite == sizeof(float), "Erreur écriture d'une valeur au master");
                }

                free(tab);
                break;
            }

            //1 valeur à envoyer
            case CM_ORDER_EXIST:
            case CM_ORDER_INSERT:
                retWrite = write(tube, &(data->elt), sizeof(float));//un élément
                myassert(retWrite == sizeof(float), "Erreur écriture de l'élément au master");
                break;

            default:
                break;
        }
    }
}

// attente de la réponse du master
void receiveAnswer(const Data *data)
{
    //TODO
    // - récupération de l'accusé de réception du master (cf. CM_ANSWER_* dans client_master.h)
    // - selon l'ordre et l'accusé de réception :
    //      . récupération de données supplémentaires du master si nécessaire
    // - affichage du résultat
    //END TODO

    int retRead;

    // retPipe = open(data->tube_m_vers_c, O_RDONLY);
    // myassert(retPipe == 0, "Erreur d'ouverture du tube master vers client en lecture");

    int ack;
    float result;
    int card, nbDistincts, nb;

    retRead = read(data->tube_m_vers_c, &ack, sizeof(int));
    myassert(retRead == sizeof(int), "Erreur lors de la lecture du résultat du master vers le client");

    switch (ack) {
        case CM_ANSWER_STOP_OK:
            printf("Arrêt du master effectué\n");
            break;

        case CM_ANSWER_HOW_MANY_OK:
            retRead = read(data->tube_m_vers_c, &card, sizeof(int));
            myassert(retRead == sizeof(int), "Erreur lecture de la cardinalité");

            retRead = read(data->tube_m_vers_c, &nbDistincts, sizeof(int));
            myassert(retRead == sizeof(int), "Erreur lecture du nombre d'éléments distincts");

            printf("Cardinalité : %d, éléments distincts : %d\n", card, nbDistincts);
            break;

        case CM_ANSWER_MINIMUM_OK:
        case CM_ANSWER_MAXIMUM_OK:
        case CM_ANSWER_SUM_OK:
            retRead = read(data->tube_m_vers_c, &result, sizeof(float));
            myassert(retRead == sizeof(float), "Erreur lors de la lecture du résultat en plus du master vers le client");

            printf("Elle a renvoyé la valeur %g\n", result);
            break;

        case CM_ANSWER_MINIMUM_EMPTY:
        case CM_ANSWER_MAXIMUM_EMPTY:
            printf("L'ensemble est vide\n");
            break;

        case CM_ANSWER_EXIST_YES:
            retRead = read(data->tube_m_vers_c, &nb, sizeof(int));
            myassert(retRead == sizeof(int), "Erreur lecture du nombre d'exemplaires");

            printf("Élément présent %d fois\n", nb);
            break;

        case CM_ANSWER_EXIST_NO:
            printf("Élément absent de l'ensemble\n");
            break;

        case CM_ANSWER_INSERT_OK:
        case CM_ANSWER_INSERT_MANY_OK:
            printf("Insertion effectuée\n");
            break;

        case CM_ANSWER_PRINT_OK:
            printf("Affichage effectué\n");
            break;

        default:
            myassert(false, "Erreur receiveAnswer : accusé de réception inconnu");
            break;
    }
}


/************************************************************************
 * Fonction principale
 ************************************************************************/
int main(int argc, char * argv[])
{
    Data data;
    parseArgs(argc, argv, &data);

    if (data.order == CM_ORDER_LOCAL)
        lauchThreads(&data);
    else
    {
        //TODO
        // - entrer en section critique :
        //       . pour empêcher que 2 clients communiquent simultanément
        //       . le mutex est déjà créé par le master
        // - ouvrir les tubes nommés (ils sont déjà créés par le master)
        //       . les ouvertures sont bloquantes, il faut s'assurer que
        //         le master ouvre les tubes dans le même ordre
        //END TODO

        //Ouverture du sémaphore de communication avec le master
        int semaphore_rdv = getSemPrecedence();
        int semaphore_mutex = getSemMutex();// Un seul client à la fois
        //Prendre les sémaphores
        semaPrendre(semaphore_mutex);        

        //Ouverture écriture
        data.tube_c_vers_m = openTubeWrOnly(NAME_PIPE_CLIENT_TO_MASTER);

        //Ouverture lecture
        data.tube_m_vers_c = openTubeRdOnly(NAME_PIPE_MASTER_TO_CLIENT);

        sendData(&data);
        receiveAnswer(&data);

        //TODO
        // - sortir de la section critique
        // - libérer les ressources (fermeture des tubes, ...)
        // - débloquer le master grâce à un second sémaphore (cf. ci-dessous)
        //
        // Une fois que le master a envoyé la réponse au client, il se bloque
        // sur un sémaphore ; le dernier point permet donc au master de continuer
        //
        // N'hésitez pas à faire des fonctions annexes ; si la fonction main
        // ne dépassait pas une trentaine de lignes, ce serait bien.

        int retClose = close(data.tube_c_vers_m);
        myassert(retClose == 0, "Erreur lors de la fermture du tube client vers master");
        retClose = close(data.tube_m_vers_c);
        myassert(retClose == 0, "Erreur lors de la fermture du tube master vers client");
        
        //Fermeture des sémaphores
        semaVendre(semaphore_rdv);
        semaVendre(semaphore_mutex);
    }
    
    return EXIT_SUCCESS;
}
