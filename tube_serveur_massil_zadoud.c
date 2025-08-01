/*
 * Serveur pour calculs géométriques via tubes nommés
 * Auteur: Massil Zadoud
 * Date: 31 Juillet 2025
 */

#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>

#define TUBE_SERVEUR "tube_serveur"
#define TUBE_CLIENT "tube_client"
#define ARCHIVE_FILE "archive_clients"
#define BUFFER_SIZE 256
#define PI 3.14

static int tube_serveur_fd = -1;
static int tube_client_fd = -1;
static FILE *archive_fp = NULL;
static int client_counter = 0;
static int client_questions[100] = {0};

/**
 * Nettoie toutes les ressources utilisées par le serveur.
 * Ferme les descripteurs de fichiers, le fichier d'archive et supprime les tubes nommés.
 */
void cleanup() {
    if (tube_serveur_fd != -1) close(tube_serveur_fd);
    if (tube_client_fd != -1) close(tube_client_fd);
    if (archive_fp) fclose(archive_fp);
    unlink(TUBE_SERVEUR);
    unlink(TUBE_CLIENT);
}

/**
 * Gestionnaire de signaux pour une fermeture propre du serveur.
 * @param sig Le signal reçu (SIGINT, SIGTERM, etc.)
 */
void signal_handler(int sig) {
    (void)sig;
    printf("\nServeur interrompu. Nettoyage en cours...\n");
    cleanup();
    exit(0);
}

/**
 * Crée un tube nommé avec les permissions appropriées.
 * @param name Le nom du tube nommé à créer
 * @return 0 en cas de succès, -1 en cas d'erreur
 */
int create_named_pipe(const char *name) {
    unlink(name);
    
    if (mkfifo(name, 0666) == -1) {
        perror("Erreur lors de la création du tube");
        return -1;
    }
    
    printf("Tube nommé '%s' créé avec succès.\n", name);
    return 0;
}

/**
 * Calcule la surface d'une forme géométrique.
 * @param dim1 Première dimension (côté, longueur, base, rayon)
 * @param dim2 Deuxième dimension (côté, largeur, hauteur, rayon)
 * @param forme Code de la forme géométrique ("C", "R", "T", "Cr")
 * @return La surface calculée ou -1 en cas d'erreur
 */
double calculer_surface(double dim1, double dim2, const char *forme) {
    if (strcmp(forme, "C") == 0) {
        return dim1 * dim1;
    } else if (strcmp(forme, "R") == 0) {
        return dim1 * dim2;
    } else if (strcmp(forme, "T") == 0) {
        return (dim1 * dim2) / 2.0;
    } else if (strcmp(forme, "Cr") == 0) {
        return PI * dim1 * dim1;
    }
    return -1;
}

/**
 * Calcule le périmètre d'une forme géométrique.
 * @param dim1 Première dimension (côté, longueur, rayon)
 * @param dim2 Deuxième dimension (côté, largeur, rayon)
 * @param forme Code de la forme géométrique ("C", "R", "Cr")
 * @return Le périmètre calculé ou -1 en cas d'erreur/non supporté
 */
double calculer_perimetre(double dim1, double dim2, const char *forme) {
    if (strcmp(forme, "C") == 0) {
        return 4 * dim1;
    } else if (strcmp(forme, "R") == 0) {
        return 2 * (dim1 + dim2);
    } else if (strcmp(forme, "Cr") == 0) {
        return 2 * PI * dim1;
    } else if (strcmp(forme, "T") == 0) {
        return -1;
    }
    return -1;
}

/**
 * Traite une requête client et génère la réponse appropriée.
 * Parse la requête, valide les paramètres et effectue le calcul demandé.
 * @param requete La requête du client au format "dim1, dim2, operation, forme"
 * @param reponse Buffer pour stocker la réponse générée
 * @param client_id Identifiant du client pour les statistiques
 */
void traiter_requete(const char *requete, char *reponse, int client_id) {
    char requete_copy[BUFFER_SIZE];
    strcpy(requete_copy, requete);
    
    if (strcmp(requete, "FIN") == 0) {
        strcpy(reponse, "Un client vient de quitter!");
        printf("Un client vient de quitter!\n");
        return;
    }
    
    if (strcmp(requete, "FINFIN") == 0) {
        strcpy(reponse, "Arrêt du serveur en cours...");
        return;
    }
    
    char *tokens[4];
    int param_count = 0;
    
    char *token = strtok(requete_copy, ",");
    while (token != NULL && param_count < 4) {
        while (*token == ' ' || *token == '\t') token++;
        
        char *end = token + strlen(token) - 1;
        while (end > token && (*end == ' ' || *end == '\t' || *end == '\n' || *end == '\r')) {
            *end = '\0';
            end--;
        }
        
        tokens[param_count] = token;
        param_count++;
        token = strtok(NULL, ",");
    }
    
    if (param_count != 4) {
        snprintf(reponse, BUFFER_SIZE, "Erreur: Format invalide. Attendu: dim1, dim2, operation, forme (reçu %d paramètres)", param_count);
        return;
    }
    
    double dim1 = atof(tokens[0]);
    double dim2 = atof(tokens[1]);
    char *operation = tokens[2];
    char *forme = tokens[3];
    
    if (dim1 <= 0 || dim2 <= 0) {
        strcpy(reponse, "Erreur: Les dimensions doivent être positives");
        return;
    }
    
    if (strcmp(operation, "Su") != 0 && strcmp(operation, "Pr") != 0) {
        snprintf(reponse, BUFFER_SIZE, "Erreur: Opération doit être 'Su' ou 'Pr' (reçu '%s')", operation);
        return;
    }
    
    if (strcmp(forme, "C") != 0 && strcmp(forme, "R") != 0 && 
        strcmp(forme, "T") != 0 && strcmp(forme, "Cr") != 0) {
        snprintf(reponse, BUFFER_SIZE, "Erreur: Forme doit être 'C', 'R', 'T' ou 'Cr' (reçu '%s')", forme);
        return;
    }
    
    double resultat;
    char forme_nom[20];
    
    if (strcmp(forme, "C") == 0) strcpy(forme_nom, "carré");
    else if (strcmp(forme, "R") == 0) strcpy(forme_nom, "rectangle");
    else if (strcmp(forme, "T") == 0) strcpy(forme_nom, "triangle");
    else if (strcmp(forme, "Cr") == 0) strcpy(forme_nom, "cercle");
    
    if (strcmp(operation, "Su") == 0) {
        resultat = calculer_surface(dim1, dim2, forme);
        if (resultat >= 0) {
            snprintf(reponse, BUFFER_SIZE, "La surface du %s est : %.2f", forme_nom, resultat);
        } else {
            strcpy(reponse, "Erreur: Calcul de surface impossible");
        }
    } else if (strcmp(operation, "Pr") == 0) {
        if (strcmp(forme, "T") == 0) {
            strcpy(reponse, "Erreur: Périmètre non supporté pour le triangle");
            return;
        }
        resultat = calculer_perimetre(dim1, dim2, forme);
        if (resultat >= 0) {
            snprintf(reponse, BUFFER_SIZE, "Le périmètre du %s est : %.2f", forme_nom, resultat);
        } else {
            strcpy(reponse, "Erreur: Calcul de périmètre impossible");
        }
    }
    
    client_questions[client_id]++;
}

/**
 * Affiche les statistiques complètes des clients à la fin du service.
 * Lit et affiche le contenu du fichier d'archive puis les scores par client.
 */
void afficher_statistiques() {
    printf("\n=== STATISTIQUES DES CLIENTS ===\n");
    
    if (archive_fp) {
        fclose(archive_fp);
        archive_fp = NULL;
    }
    
    FILE *fp = fopen(ARCHIVE_FILE, "r");
    if (fp) {
        printf("\nContenu de l'archive:\n");
        printf("=====================\n");
        char line[BUFFER_SIZE];
        while (fgets(line, sizeof(line), fp)) {
            printf("%s", line);
        }
        fclose(fp);
        printf("\n");
    } else {
        printf("\nErreur: Impossible d'ouvrir le fichier d'archive\n");
    }
    
    printf("Score des clients:\n");
    printf("==================\n");
    for (int i = 1; i <= client_counter; i++) {
        if (client_questions[i] > 0) {
            printf("Client %d : %d question(s)\n", i, client_questions[i]);
        }
    }
    
    printf("\nMerci d'utiliser mon service\n");
}

/**
 * Initialise le serveur, crée les tubes nommés, gère la communication avec les clients
 * et traite les requêtes.
 * @return 0 en cas de succès, 1 en cas d'erreur
 */
int main() {
    char buffer[BUFFER_SIZE];
    char reponse[BUFFER_SIZE];
    int running = 1;
    
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    
    printf("=== SERVEUR DE CALCULS GÉOMÉTRIQUES ===\n");
    printf("Démarrage du serveur...\n");
    
    if (create_named_pipe(TUBE_SERVEUR) == -1 || create_named_pipe(TUBE_CLIENT) == -1) {
        fprintf(stderr, "Erreur lors de la création des tubes nommés\n");
        exit(1);
    }
    
    archive_fp = fopen(ARCHIVE_FILE, "w");
    if (!archive_fp) {
        perror("Erreur lors de l'ouverture du fichier d'archive");
        cleanup();
        exit(1);
    }
    fprintf(archive_fp, "=== ARCHIVE DES REQUÊTES ===\n");
    fflush(archive_fp);
    
    printf("Serveur prêt. En attente de clients...\n");
    
    while (running) {
        tube_serveur_fd = open(TUBE_SERVEUR, O_RDONLY);
        if (tube_serveur_fd == -1) {
            perror("Erreur lors de l'ouverture du tube serveur");
            break;
        }
        
        ssize_t bytes_read = read(tube_serveur_fd, buffer, sizeof(buffer) - 1);
        if (bytes_read > 0) {
            buffer[bytes_read] = '\0';
            
            int client_id;
            char requete_pure[BUFFER_SIZE];
            
            if (sscanf(buffer, "CLIENT_%d:%[^\n]", &client_id, requete_pure) == 2) {
                if (client_id > client_counter) {
                    client_counter = client_id;
                }
                
                printf("Requête reçue du Client %d: %s\n", client_id, requete_pure);
                
                traiter_requete(requete_pure, reponse, client_id);
                
                fprintf(archive_fp, "Client %d - Requête: %s\n", client_id, requete_pure);
                fprintf(archive_fp, "Client %d - Réponse: %s\n\n", client_id, reponse);
                fflush(archive_fp);
                
                if (strcmp(requete_pure, "FINFIN") == 0) {
                    running = 0;
                    afficher_statistiques();
                }
                
                tube_client_fd = open(TUBE_CLIENT, O_WRONLY);
                if (tube_client_fd != -1) {
                    char reponse_complete[512];
                    snprintf(reponse_complete, sizeof(reponse_complete), "CLIENT_%d:%s", client_id, reponse);
                    write(tube_client_fd, reponse_complete, strlen(reponse_complete));
                    close(tube_client_fd);
                    tube_client_fd = -1;
                }
                
                printf("Réponse envoyée au Client %d: %s\n\n", client_id, reponse);
            }
        }
        
        close(tube_serveur_fd);
        tube_serveur_fd = -1;
        
        if (bytes_read <= 0) {
            sleep(1);
        }
    }
    
    cleanup();
    printf("Serveur arrêté.\n");
    return 0;
}