# TP2 - Système Client/Serveur avec Tubes Nommés

**Cours**: INF-3173-40 (Principes des systèmes d'exploitation)  
**Auteur**: Massil Zadoud  
**Date**: Juillet 2025  

## Description

Programme client/serveur en C utilisant des tubes nommés pour effectuer des calculs géométriques (surfaces et périmètres).

## Compilation

```bash
make all
```

## Utilisation

### 1. Démarrer le serveur
```bash
./tube_serveur_massil_zadoud
```

### 2. Démarrer les clients (maximum 3)
Dans des terminaux séparés :
```bash
./tube_client_massil_zadoud
```

## Format des requêtes

```
dimension1, dimension2, opération, forme
```

### Exemples
- Surface carré : `5, 5, Su, C`
- Surface rectangle : `4, 6, Su, R`
- Surface triangle : `3, 4, Su, T`
- Surface cercle : `3, 3, Su, Cr`
- Périmètre carré : `5, 5, Pr, C`
- Périmètre rectangle : `4, 6, Pr, R`
- Périmètre cercle : `3, 3, Pr, Cr`

### Commandes spéciales
- `MENU` - Afficher l'aide
- `FIN` - Quitter le client
- `FINFIN` - Arrêter le serveur et tous les clients

## Codes

**Formes :**
- `C` - Carré
- `R` - Rectangle  
- `T` - Triangle
- `Cr` - Cercle

**Opérations :**
- `Su` - Surface
- `Pr` - Périmètre (non supporté pour triangle)

## Nettoyage

```bash
make clean
```

## Fichiers générés

- `tube_serveur` et `tube_client` - Tubes nommés
- `archive_clients` - Archive des requêtes/réponses
- `client_slots` - Gestion des slots clients