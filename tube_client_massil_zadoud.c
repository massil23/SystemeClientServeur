/*
 * Client pour calculs géométriques via tubes nommés
 * Un seul programme client à exécuter dans différents terminaux
 * Auteur: Massil Zadoud
 * Date: 31 Juillet 2025
 */

#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <semaphore.h>
#include <errno.h>
#include <signal.h>
#include <sys/stat.h>

#define TUBE_SERVEUR "tube_serveur"
#define TUBE_CLIENT "tube_client"
#define BUFFER_SIZE 256

static int client_id = 0;
sem_t *client_semaphore;
const char *SEM_NAME = "/client_sync_sem";

void liberer_client_id(int id);

/**
 * Nettoie toutes les ressources utilisées par le client.
 * Libère l'ID client et ferme le sémaphore.
 */
void cleanup() {
    if (client_id > 0) {
        liberer_client_id(client_id);
    }
    
    if (client_semaphore) {
        sem_close(client_semaphore);
    }
}

/**
 * Gestionnaire de signaux pour une fermeture propre du client.
 * @param sig Le signal reçu (SIGINT, SIGTERM, etc.)
 */
void signal_handler(int sig) {
    (void)sig;
    printf("\nClient %d interrompu.\n", client_id);
    cleanup();
    exit(0);
}

/**
 * Obtient un ID client unique parmi les 3 slots disponibles.
 * Utilise un fichier et un sémaphore pour gérer l'attribution des IDs.
 * @return L'ID client attribué (1-3) ou -1 si tous les slots sont occupés
 */
int obtenir_client_id() {
    sem_t *id_sem;
    const char *ID_SEM_NAME = "/client_id_sem";
    
    id_sem = sem_open(ID_SEM_NAME, O_CREAT, 0644, 1);
    if (id_sem == SEM_FAILED) {
        perror("Erreur sémaphore ID");
        return -1;
    }
    
    sem_wait(id_sem);
    
    FILE *id_file = fopen("client_slots", "r+");
    int slots[3] = {0, 0, 0};
    
    if (id_file) {
        fscanf(id_file, "%d %d %d", &slots[0], &slots[1], &slots[2]);
        fclose(id_file);
    }
    
    int client_id = -1;
    for (int i = 0; i < 3; i++) {
        if (slots[i] == 0) {
            slots[i] = 1;
            client_id = i + 1;
            break;
        }
    }
    
    if (client_id == -1) {
        printf("Erreur: Maximum 3 clients autorisés. Tous les slots sont occupés.\n");
        sem_post(id_sem);
        sem_close(id_sem);
        return -1;
    }
    
    id_file = fopen("client_slots", "w");
    if (id_file) {
        fprintf(id_file, "%d %d %d", slots[0], slots[1], slots[2]);
        fclose(id_file);
    }
    
    sem_post(id_sem);
    sem_close(id_sem);
    
    return client_id;
}

/**
 * Libère un slot client à la fermeture du programme.
 * Met à jour le fichier des slots pour marquer l'ID comme disponible.
 * @param id L'ID client à libérer (1-3)
 */
void liberer_client_id(int id) {
    if (id < 1 || id > 3) return;
    
    sem_t *id_sem;
    const char *ID_SEM_NAME = "/client_id_sem";
    
    id_sem = sem_open(ID_SEM_NAME, 0);
    if (id_sem == SEM_FAILED) return;
    
    sem_wait(id_sem);
    
    FILE *id_file = fopen("client_slots", "r+");
    int slots[3] = {0, 0, 0};
    
    if (id_file) {
        fscanf(id_file, "%d %d %d", &slots[0], &slots[1], &slots[2]);
        fclose(id_file);
    }
    
    slots[id - 1] = 0;
    
    id_file = fopen("client_slots", "w");
    if (id_file) {
        fprintf(id_file, "%d %d %d", slots[0], slots[1], slots[2]);
        fclose(id_file);
    }
    
    sem_post(id_sem);
    sem_close(id_sem);
}

/**
 * Envoie une requête au serveur et reçoit la réponse en utilisant
 * les sémaphores pour synchroniser l'accès aux tubes nommés.
 * @param requete La requête à envoyer au serveur
 * @return 0 en cas de succès, -1 en cas d'erreur
 */
int envoyer_requete(const char *requete) {
    int tube_serveur_fd, tube_client_fd;
    char buffer[BUFFER_SIZE];
    char requete_complete[BUFFER_SIZE];
    
    snprintf(requete_complete, sizeof(requete_complete), "CLIENT_%d:%s", client_id, requete);
    
    sem_wait(client_semaphore);
    
    tube_serveur_fd = open(TUBE_SERVEUR, O_WRONLY);
    if (tube_serveur_fd == -1) {
        perror("Erreur lors de l'ouverture du tube serveur");
        sem_post(client_semaphore);
        return -1;
    }
    
    ssize_t bytes_written = write(tube_serveur_fd, requete_complete, strlen(requete_complete));
    if (bytes_written == -1) {
        perror("Erreur lors de l'envoi de la requête");
        close(tube_serveur_fd);
        sem_post(client_semaphore);
        return -1;
    }
    
    fsync(tube_serveur_fd);
    close(tube_serveur_fd);
    
    tube_client_fd = open(TUBE_CLIENT, O_RDONLY);
    if (tube_client_fd == -1) {
        perror("Erreur lors de l'ouverture du tube client");
        sem_post(client_semaphore);
        return -1;
    }
    
    ssize_t bytes_read = read(tube_client_fd, buffer, sizeof(buffer) - 1);
    if (bytes_read > 0) {
        buffer[bytes_read] = '\0';
        
        int response_client_id;
        char reponse_pure[BUFFER_SIZE];
        
        if (sscanf(buffer, "CLIENT_%d:%[^\n]", &response_client_id, reponse_pure) == 2) {
            if (response_client_id == client_id) {
                printf("Réponse: %s\n", reponse_pure);
            } else {
                close(tube_client_fd);
                sem_post(client_semaphore);
                sleep(1);
                return envoyer_requete(requete);
            }
        } else {
            printf("Réponse: %s\n", buffer);
        }
    } else {
        printf("Erreur lors de la lecture de la réponse\n");
    }
    
    close(tube_client_fd);
    sem_post(client_semaphore);
    
    return 0;
}

/**
 * Valide le format et la cohérence d'une requête client.
 * Vérifie la syntaxe et la validité des paramètres.
 * @param requete La requête à valider
 * @return 1 si la requête est valide, 0 sinon
 */
int valider_requete(const char *requete) {
    if (strcmp(requete, "FIN") == 0 || strcmp(requete, "FINFIN") == 0 || strcmp(requete, "MENU") == 0) {
        return 1;
    }
    
    char requete_copy[BUFFER_SIZE];
    strcpy(requete_copy, requete);
    
    char *token;
    int param_count = 0;
    double dim1, dim2;
    char operation[10], forme[10];
    
    token = strtok(requete_copy, ",");
    while (token != NULL && param_count < 4) {
        while (*token == ' ') token++;
        
        switch (param_count) {
            case 0:
                dim1 = atof(token);
                if (dim1 <= 0) {
                    printf("Erreur: La première dimension doit être positive\n");
                    return 0;
                }
                break;
            case 1:
                dim2 = atof(token);
                if (dim2 <= 0) {
                    printf("Erreur: La deuxième dimension doit être positive\n");
                    return 0;
                }
                break;
            case 2:
                strcpy(operation, token);
                if (strcmp(operation, "Su") != 0 && strcmp(operation, "Pr") != 0) {
                    printf("Erreur: Opération doit être 'Su' ou 'Pr'\n");
                    return 0;
                }
                break;
            case 3:
                strcpy(forme, token);
                if (strcmp(forme, "C") != 0 && strcmp(forme, "R") != 0 && 
                    strcmp(forme, "T") != 0 && strcmp(forme, "Cr") != 0) {
                    printf("Erreur: Forme doit être 'C', 'R', 'T' ou 'Cr'\n");
                    return 0;
                }
                if (strcmp(operation, "Pr") == 0 && strcmp(forme, "T") == 0) {
                    printf("Erreur: Le périmètre n'est pas supporté pour le triangle\n");
                    return 0;
                }
                break;
        }
        param_count++;
        token = strtok(NULL, ",");
    }
    
    if (param_count != 4) {
        printf("Erreur: Format incorrect. Utilisez: dim1, dim2, operation, forme\n");
        return 0;
    }
    
    return 1;
}

/**
 * Affiche le menu d'aide avec les formats de requête supportés.
 */
void afficher_menu() {
    printf("\n=== MENU CLIENT %d ===\n", client_id);
    printf("Formats de requête supportés:\n");
    printf("  Surface d'un carré (côté 5): 5, 5, Su, C\n");
    printf("  Surface d'un rectangle (4x6): 4, 6, Su, R\n");
    printf("  Surface d'un triangle (base 3, hauteur 4): 3, 4, Su, T\n");
    printf("  Surface d'un cercle (rayon 3): 3, 3, Su, Cr\n");
    printf("  Périmètre d'un carré (côté 5): 5, 5, Pr, C\n");
    printf("  Périmètre d'un rectangle (4x6): 4, 6, Pr, R\n");
    printf("  Périmètre d'un cercle (rayon 3): 3, 3, Pr, Cr\n");
    printf("\nCommandes spéciales:\n");
    printf("  FIN - Quitter ce client\n");
    printf("  FINFIN - Arrêter tous les clients et le serveur\n");
    printf("  MENU - Afficher ce menu\n");
    printf("=====================\n");
}

/**
 * Fonction principale du client.
 * Initialise le client, obtient un ID unique, se connecte au serveur
 * et traite les commandes utilisateur jusqu'à la fermeture.
 * @return 0 en cas de succès, 1 en cas d'erreur
 */
int main() {
    char requete[BUFFER_SIZE];
    int running = 1;
    
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    
    client_id = obtenir_client_id();
    if (client_id == -1) {
        printf("Impossible de démarrer le client. Maximum 3 clients autorisés.\n");
        printf("Fermez un client existant avant d'en démarrer un nouveau.\n");
        exit(1);
    }
    
    printf("=== CLIENT %d DE CALCULS GÉOMÉTRIQUES ===\n", client_id);
    printf("Connexion au serveur...\n");
    
    client_semaphore = sem_open(SEM_NAME, O_CREAT, 0644, 1);
    if (client_semaphore == SEM_FAILED) {
        perror("Erreur lors de la création du sémaphore");
        exit(1);
    }
    
    if (access(TUBE_SERVEUR, F_OK) == -1 || access(TUBE_CLIENT, F_OK) == -1) {
        printf("Erreur: Les tubes nommés n'existent pas.\n");
        printf("Assurez-vous que le serveur est démarré d'abord.\n");
        cleanup();
        exit(1);
    }
    
    printf("Connexion établie. Tapez 'MENU' pour voir les options.\n");
    
    while (running) {
        printf("\nClient %d> ", client_id);
        fflush(stdout);
        
        if (fgets(requete, sizeof(requete), stdin) == NULL) {
            break;
        }
        
        requete[strcspn(requete, "\n")] = 0;
        
        if (strlen(requete) == 0) {
            continue;
        }
        
        if (strcmp(requete, "MENU") == 0) {
            afficher_menu();
            continue;
        }
        
        if (!valider_requete(requete)) {
            continue;
        }
        
        if (envoyer_requete(requete) == -1) {
            printf("Erreur lors de l'envoi de la requête\n");
            continue;
        }
        
        if (strcmp(requete, "FIN") == 0 || strcmp(requete, "FINFIN") == 0) {
            running = 0;
        }
    }
    
    cleanup();
    printf("Client %d terminé.\n", client_id);
    return 0;
}