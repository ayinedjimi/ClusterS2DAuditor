# 🚀 ClusterS2DAuditor


**Développé par**: Ayi NEDJIMI Consultants
**Version**: 1.0

# 🚀 Vérifier que vous êtes sur un nœud de cluster


# 🚀 Vérifier le service Cluster


# 🚀 Démarrer si nécessaire


# 🚀 Vérifier Storage Spaces Direct


# 🚀 Sur chaque nœud: Installer les fonctionnalités

# 🚀 Sur le premier nœud: Tester le cluster

# 🚀 Créer le cluster

# 🚀 Configurer un témoin cloud (recommandé pour tests)

# 🚀 Activer Storage Spaces Direct

# 🚀 Vérifier les adaptateurs réseau

# 🚀 Activer RDMA si supporté

# 🚀 Vérifier SMB Multichannel

## 📋 Description

ClusterS2DAuditor est un outil d'audit complet pour clusters Windows Server avec Storage Spaces Direct (S2D). Il vérifie la santé du cluster, l'état des nœuds, la configuration du quorum, les volumes partagés (CSV), et détecte les alertes S2D (disques dégradés, tâches de réparation/rééquilibrage). L'outil utilise PowerShell pour interroger les cmdlets FailoverClusters et Storage.

### Fonctionnalités principales

- **Informations cluster** : Nom, configuration générale
- **État des nœuds** : En ligne, Hors ligne, état détaillé
- **Volumes partagés (CSV)** : Comptage et état
- **Configuration quorum** :
  - Disque témoin
  - Témoin cloud (Azure)
  - Témoin partage de fichiers
  - Majorité de nœuds
- **Santé Storage Spaces Direct** :
  - HealthStatus du StorageSubsystem
  - Disques physiques dégradés
  - Tâches de réparation/rééquilibrage en cours
- **Réseau** :
  - Détection RDMA (Remote Direct Memory Access)
  - SMB Multichannel (implicite dans S2D)
- **Test de connectivité** : Ping des nœuds du cluster
- **Export CSV UTF-8** : Rapport d'audit complet
- **Logging détaillé** : Traçabilité dans %TEMP%


## 📌 Prérequis

- **OS** : Windows Server 2016+ (avec Failover Clustering et S2D)
- **Rôle** :
  - Failover Clustering installé
  - Storage Spaces Direct activé (optionnel mais recommandé)
- **Privilèges** :
  - Administrateur local
  - Membre du groupe Cluster Administrators
- **Accès** : Doit être exécuté sur un nœud du cluster
- **PowerShell** : Version 5.1+ avec modules FailoverClusters et Storage
- **Compilateur** : Visual Studio 2019/2022 avec SDK Windows 10+


## Compilation

1. Ouvrez **Developer Command Prompt for VS**
2. Naviguez vers le répertoire du projet
3. Exécutez :

```batch
go.bat
```

Le script compile avec :
- `/EHsc` : Gestion exceptions C++
- `/W4` : Warnings niveau 4
- `/std:c++17` : Standard C++17
- `/D _WIN32_DCOM` : Support COM/WMI
- Libs : `wbemuuid.lib`, `ole32.lib`, `oleaut32.lib`, `comctl32.lib`


# 🚀 Vérifier le nom du cluster

# 🚀 Si erreur, vérifier le service

# 🚀 Vérifier l'appartenance au groupe

# 🚀 Lister manuellement les nœuds

# 🚀 Vérifier l'état du cluster

# 🚀 Vérifier S2D

# 🚀 Si non activé

# 🚀 Vérifier le pool

# 🚀 Tester manuellement

# 🚀 Vérifier la résolution DNS

# 🚀 Vérifier l'état du cluster

## 🚀 Utilisation

### Lancement

```batch
ClusterS2DAuditor.exe
```

**Important** :
1. Exécutez en tant qu'administrateur
2. Lancez depuis un **nœud du cluster** (pas depuis un poste distant)
3. Le service Cluster (ClusSvc) doit être démarré

### Vérification des prérequis

```powershell
Get-ClusterNode -ErrorAction SilentlyContinue

Get-Service -Name ClusSvc

Start-Service -Name ClusSvc

Get-ClusterStorageSpacesDirect
```

### Interface

L'interface affiche une ListView avec les colonnes suivantes :

| Colonne | Description |
|---------|-------------|
| **Nœud** | Nom du nœud du cluster |
| **État** | En ligne / Hors ligne |
| **CSV** | Nombre de volumes partagés cluster |
| **Témoin** | Type de quorum witness configuré |
| **Santé S2D** | HealthStatus de Storage Spaces Direct |
| **Alertes** | Alertes et avertissements détectés |

### Boutons de contrôle

- **Auditer Cluster** : Lance l'analyse complète via PowerShell
- **Exporter Rapport** : Sauvegarde les résultats en CSV UTF-8
- **Tester Connectivité Nœuds** : Ping tous les nœuds du cluster

### Interprétation des résultats

#### État des nœuds

| État | Signification | Action |
|------|---------------|--------|
| **En ligne** | Nœud actif et fonctionnel | Aucune action |
| **Hors ligne** | Nœud inaccessible ou arrêté | Vérifier connectivité réseau et service Cluster |
| **Inconnu** | État indéterminé | Renouveler l'audit |

#### Types de témoin (Quorum)

| Type | Description | Recommandation |
|------|-------------|----------------|
| **Disque témoin** | Disque partagé pour quorum | Classique pour clusters < 5 nœuds |
| **Témoin cloud** | Azure Cloud Witness | Recommandé pour clusters distribués |
| **Témoin partage** | Partage SMB | Alternative quand pas de disque disponible |
| **Majorité nœuds** | Nombre impair de nœuds uniquement | Pour clusters 3+ nœuds sans témoin |
| **Nœuds + Disque** | Majorité de nœuds + disque témoin | Configuration optimale |

#### Santé S2D

| Statut | Signification | Action |
|--------|---------------|--------|
| **Sain** | Tous disques et pools fonctionnels | Aucune action |
| **Avertissement** | Problème mineur (disque préventif) | Surveiller, planifier maintenance |
| **Défaillant** | Défaillance critique | Intervention immédiate requise |

#### Alertes typiques

| Alerte | Signification | Action |
|--------|---------------|--------|
| `[Réparation en cours]` | S2D répare des données | Normal après panne disque, surveiller |
| `[Rééquilibrage]` | Redistribution des données | Normal après ajout/retrait disque |
| `[X disque(s) dégradé(s)]` | Disques en défaillance | Remplacer disques rapidement |
| `RDMA: Non détecté` | Pas d'adaptateurs RDMA | Performance réduite, envisager ajout RDMA |


# 🚀 Informations cluster

# 🚀 Nœuds

# 🚀 Volumes partagés

# 🚀 Quorum

# 🚀 Santé S2D

# 🚀 Tâches de stockage

# 🚀 Disques dégradés

# 🚀 RDMA

# 🚀 Test connectivité

## Environnement LAB-CONTROLLED

**AVERTISSEMENT** : Cet outil est destiné **uniquement** aux environnements de test, développement et audit interne.

### Limitations d'usage

- **Interdiction** : Auditer des clusters de production sans autorisation écrite
- **Modifications** : Ne JAMAIS modifier la configuration du cluster via l'outil
- **Confidentialité** : Les rapports contiennent des informations critiques d'infrastructure

### Configuration de test recommandée

#### Création d'un cluster S2D de test (3 nœuds)

```powershell
Install-WindowsFeature -Name "Failover-Clustering", "Hyper-V", "File-Services" -IncludeManagementTools

Test-Cluster -Node Node1, Node2, Node3

New-Cluster -Name "TestCluster" -Node Node1, Node2, Node3 -NoStorage

Set-ClusterQuorum -CloudWitness -AccountName "mystorageaccount" -AccessKey "key"

Enable-ClusterStorageSpacesDirect -Verbose
```

#### Configuration réseau pour S2D

```powershell
Get-NetAdapter

Enable-NetAdapterRdma -Name "Ethernet 2"

Get-SmbClientConfiguration | Select EnableMultiChannel
```


## Fichiers de log

Emplacement :
```
%TEMP%\WinTools_ClusterS2DAuditor_log.txt
```

Format :
```
2025-01-15 15:30:45 - === Démarrage de ClusterS2DAuditor ===
2025-01-15 15:30:46 - Début de l'audit via PowerShell
2025-01-15 15:30:48 - Cluster détecté: TestCluster
2025-01-15 15:30:50 - Audit terminé: 3 nœud(s)
2025-01-15 15:31:15 - Connectivité OK: Node1
2025-01-15 15:31:16 - Connectivité OK: Node2
2025-01-15 15:31:17 - Connectivité OK: Node3
```


## Limitations techniques

1. **Fallback PowerShell** : L'outil utilise PowerShell pour TOUTES les opérations. Une version native avec `clusapi.lib` serait plus performante mais plus complexe.

2. **Timeout PowerShell** : Les commandes ont un timeout de 30 secondes. Sur des clusters très chargés ou avec latence réseau, cela peut être insuffisant.

3. **Parsing simplifié** : L'analyse de la sortie PowerShell est basique (recherche de mots-clés). Un parsing XML via `-OutputFormat` serait plus robuste.

4. **RDMA** : La détection RDMA compte les adaptateurs mais ne vérifie pas leur utilisation effective par SMB Direct.

5. **Performances** : L'exécution de multiples commandes PowerShell est lente. L'audit d'un cluster de 16 nœuds peut prendre 1-2 minutes.

6. **Permissions** : Nécessite l'exécution locale sur un nœud. L'audit distant nécessiterait WinRM et CredSSP.


## 🔧 Dépannage

### Erreur "Impossible d'accéder au cluster"

**Causes** :
- Pas sur un nœud du cluster
- Service Cluster arrêté
- Privilèges insuffisants

**Solution** :
```powershell
Get-Cluster

Get-Service ClusSvc | Start-Service

Get-LocalGroupMember -Group "Administrators"
```

### "Aucun nœud de cluster détecté"

**Causes** :
- Cluster non créé
- Erreur de parsing de la sortie PowerShell
- Cluster dans un état dégradé

**Solution** :
```powershell
Get-ClusterNode

Get-ClusterResource | Where-Object {$_.ResourceType -eq "Physical Disk"}
```

### Santé S2D "Inconnu"

**Causes** :
- S2D non activé
- Pas de pool de stockage
- Module Storage PowerShell manquant

**Solution** :
```powershell
Get-ClusterStorageSpacesDirect

Enable-ClusterStorageSpacesDirect

Get-StoragePool
```

### Test de connectivité échoue

**Causes** :
- Pare-feu bloque ICMP
- Nom DNS non résolu
- Nœud réellement hors ligne

**Solution** :
```powershell
Test-Connection -ComputerName Node1

Resolve-DnsName Node1

Get-ClusterNode | Select Name, State
```


## Commandes PowerShell utilisées

L'outil exécute les cmdlets suivantes :

```powershell
Get-Cluster | Format-List

Get-ClusterNode | Format-Table Name, State -AutoSize

Get-ClusterSharedVolume | Format-List

Get-ClusterQuorum | Format-List

Get-StorageSubSystem | Where-Object {$_.FriendlyName -like '*Cluster*'} | Select-Object -ExpandProperty HealthStatus

Get-StorageJob | Where-Object {$_.JobState -eq 'Running'}

Get-PhysicalDisk | Where-Object {$_.HealthStatus -ne 'Healthy'}

Get-NetAdapter | Where-Object {$_.RdmaEnabled -eq $true}

Test-Connection -ComputerName <node> -Count 1 -Quiet
```


## 🔒 Sécurité et Éthique

### Utilisation responsable

- **Autorisation** : N'auditez que vos propres clusters ou avec autorisation écrite
- **Lecture seule** : L'outil ne modifie RIEN dans le cluster
- **Confidentialité** : Les rapports révèlent l'architecture critique - protégez-les
- **Production** : Sur clusters de production, planifier l'audit en dehors des heures de pointe

### Bonnes pratiques pour clusters S2D

#### Configuration quorum

1. **Clusters 2 nœuds** : Témoin obligatoire (disque ou cloud)
2. **Clusters 3+ nœuds impairs** : Témoin optionnel mais recommandé
3. **Clusters pairs** : Témoin fortement recommandé
4. **Témoin cloud** : Idéal pour géo-réplication ou sites distants

#### Maintenance S2D

1. **Disques dégradés** : Remplacer dans les 24h (redondance réduite)
2. **Réparation** : Ne PAS interrompre (perte de données possible)
3. **Rééquilibrage** : Peut être mis en pause si impact performance
4. **Mise à jour** : Utiliser Cluster-Aware Updating (CAU)

#### Performance

1. **RDMA** : Activer sur TOUS les adaptateurs de stockage (iWARP, RoCE, InfiniBand)
2. **SMB Multichannel** : Automatique avec S2D, vérifier `Get-SmbMultichannelConnection`
3. **CSV Cache** : Configurer selon RAM disponible (`(Get-Cluster).BlockCacheSize`)


## Support

- **Email** : support@ayinedjimi-consultants.com
- **Documentation** :
  - [Storage Spaces Direct](https://learn.microsoft.com/windows-server/storage/storage-spaces/storage-spaces-direct-overview)
  - [Failover Clustering](https://learn.microsoft.com/windows-server/failover-clustering/failover-clustering-overview)
  - [RDMA et SMB Direct](https://learn.microsoft.com/windows-server/storage/file-server/smb-direct)
  - [Cluster Quorum](https://learn.microsoft.com/windows-server/failover-clustering/manage-cluster-quorum)


## Références techniques

### Architecture S2D

```
┌─────────────┐  ┌─────────────┐  ┌─────────────┐
│   Node 1    │  │   Node 2    │  │   Node 3    │
│             │  │             │  │             │
│ ┌─────────┐ │  │ ┌─────────┐ │  │ ┌─────────┐ │
│ │   VMs   │ │  │ │   VMs   │ │  │ │   VMs   │ │
│ └─────────┘ │  │ └─────────┘ │  │ └─────────┘ │
│ ┌─────────┐ │  │ ┌─────────┐ │  │ ┌─────────┐ │
│ │   CSV   │◄─┼──┼►│   CSV   │◄─┼──┼►│   CSV   │ │
│ └─────────┘ │  │ └─────────┘ │  │ └─────────┘ │
│ ┌─────────┐ │  │ ┌─────────┐ │  │ ┌─────────┐ │
│ │S2D Pool │◄─┼──┼►│S2D Pool │◄─┼──┼►│S2D Pool │ │
│ └─────────┘ │  │ └─────────┘ │  │ └─────────┘ │
│ SSD + HDD   │  │ SSD + HDD   │  │ SSD + HDD   │
└─────────────┘  └─────────────┘  └─────────────┘
       │                │                │
       └────────────────┼────────────────┘
                   10/25/100 GbE
                    (RDMA)
```


## 📄 Licence

Copyright (c) 2025 Ayi NEDJIMI Consultants

Outil distribué à des fins éducatives et de recherche. Usage commercial soumis à licence.

- --

**Développé avec expertise par Ayi NEDJIMI Consultants**
*Infrastructure hyperconvergée et clusters haute disponibilité*


- --

<div align="center">

**⭐ Si ce projet vous plaît, n'oubliez pas de lui donner une étoile ! ⭐**

</div>

- --

<div align="center">

**⭐ Si ce projet vous plaît, n'oubliez pas de lui donner une étoile ! ⭐**

</div>

- --

<div align="center">

**⭐ Si ce projet vous plaît, n'oubliez pas de lui donner une étoile ! ⭐**

</div>

- --

<div align="center">

**⭐ Si ce projet vous plaît, n'oubliez pas de lui donner une étoile ! ⭐**

</div>

---

<div align="center">

**⭐ Si ce projet vous plaît, n'oubliez pas de lui donner une étoile ! ⭐**

</div>