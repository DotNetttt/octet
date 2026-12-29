# Vérification d’Octet 2.2.0

[Guide français](quick-start.fr.txt) · [Test details in English](TESTING.md)

Les essais ont utilisé un service en mémoire et un profil portable indépendant d’Azahar 2127.1.1. Tous les titres destinés à la suppression étaient des homebrews de test. Aucun jeu personnel ni profil existant n’a servi aux essais.

## Raccourcis NDS de la version 2.2.0

Le 3DSX et le CIA installé ont chacun créé un raccourci de démonstration en partant d’une SD virtuelle sans dossier `/_nds/`. Les six fichiers copiés sont identiques aux originaux. Chaque raccourci de 192 000 octets se trouve dans la zone DSiWare émulée, avec le chemin du fichier choisi. Le test du format 3DS a préservé un fichier de configuration personnalisé. Aucun CIA de raccourci n’a été écrit sur la carte.

Les tests vérifient les identifiants, les fichiers déjà présents, le manque d’espace, l’annulation et les bannières animées. Le vérificateur de paquets contrôle les deux RomFS, les fichiers intégrés et les sommes de contrôle du raccourci. Azahar simule partiellement l’installation et son enregistreur a parfois signalé une erreur après la demande de fermeture. Les journaux et les fichiers ont donc été vérifiés séparément. Le démarrage d’un jeu DS sur console réelle reste à vérifier.

## Raccourcis et bannière de la version 2.1.0

Azahar a installé le CIA sous l’identifiant `000400000EC76100` avec la version 2064. Le 3DSX a exporté un raccourci à partir d’un fichier de démonstration. Le CIA obtenu était identique à celui du test sur PC. L’application installée a aussi créé une entrée sur la SD virtuelle. Avec des fichiers de substitution pour YANBF, le raccourci a écrit le chemin `sd:/roms/nds/Demo.nds`. La lecture d’un jeu DS et l’affichage du modèle 3D sur le menu HOME restent à vérifier sur console. L’enregistreur vidéo d’Azahar a parfois signalé une erreur après la demande de fermeture.

Le test de paquet compare la géométrie 3D décompressée aux 80 168 octets du modèle CGFX et les deux canaux du jingle aux fichiers source.

## Palettes et aperçus de la version 2.0.1

Le CIA a été installé dans un profil Azahar isolé avec le numéro de version 2049. Il a repris la langue française et la palette Mangue enregistrées par la version 3DS. Les captures des six palettes dans chaque onglet montrent que le fond et les menus changent sur les deux écrans. Le triangle reste rouge.

L’enregistreur d’Azahar a parfois produit un fichier vidéo vide ou signalé une erreur après l’appel à `CloseApplication`. Les journaux d’essais distincts sans vidéo confirment la demande de fermeture normale par START dans les versions CIA, 3DS et 3DSX.

`make tests` contrôle un contraste minimal de 4,5 pour 1 sur les associations de texte et de fond testées. `make preview` vérifie les pixels des deux écrans pour chaque palette et chaque onglet, y compris les barres des paramètres. Les aperçus fixes de test vont dans `build/`. Les [captures du README](ICONS.md) proviennent d’un catalogue d’exemple sur PC. Aucun jeu de cette galerie n’a été installé dans Azahar.

## Délai de lancement

Cinq mesures par version dans le même profil Old 3DS ont donné une médiane de **2,367 s en 2.0.1** et **1,436 s en 2.1.0**. Le délai jusqu’à la première commande acceptée baisse d’environ 39 % dans cet essai. La mesure inclut le démarrage de l’émulateur. Avec le tri par taille, la grille devient accessible dès que la fiche ciblée est chargée. Les autres icônes arrivent pendant la navigation. Le tri par nom attend seulement l’onglet actif. Voir les [mesures détaillées](TESTING.md#startup-timing).

### Comparaison précédente entre 1.0.0 et 2.0.0

Deux exécutables 3DSX ont été lancés directement dans le même profil Old 3DS. Le catalogue comprenait 60 applications SD, un DSiWare et 120 titres système masqués. Chaque entrée avait un identifiant distinct. Les mêmes réglages ont été utilisés, avec tri par taille et vue grille.

La mesure commence à la création du processus Azahar et s’arrête à la première écriture des préférences après une commande **Y** répétée. Elle inclut donc le démarrage de l’émulateur et l’intervalle entre deux pressions. Le chargement des icônes hors écran et le nouveau tri alphabétique peuvent se terminer ensuite.

| Version | Essai 1 | Essai 2 | Essai 3 | Médiane | Appels de lecture des fiches AM |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1.0.0 | 15,563 s | 15,432 s | 15,458 s | 15,458 s | 181 |
| 2.0.0 | 2,387 s | 2,385 s | 2,351 s | 2,385 s | 3 |

Le résultat dépend du profil, de l’ordinateur et du catalogue. Ce délai reste à mesurer sur console physique. Octet vérifie les identifiants des deux supports, lit les fiches visibles par groupes de 32, puis charge en priorité la page affichée en tri par taille. Si une requête groupée échoue, les entrées sont relues séparément. Les données illisibles sont verrouillées.

## Vérifications sur PC

Les 14 suites de `make tests` couvrent les 65 536 catégories possibles sur les deux supports, 15 000 étapes de navigation, la lecture des bannières, les noms français et anglais, la migration des options, les six palettes, le chargement progressif et la création de raccourcis NDS.

Les scénarios de suppression incluent les mauvaises combinaisons de touches, les confirmations interrompues, la mise en veille, le changement de version, de taille, de type ou d’hôte, les données incohérentes, l’accès refusé et un titre toujours présent après un retour positif. Le lot utilisateur ne peut pas appeler la commande système.

[L’aperçu animé](dsi-animation.png) utilise une bannière DSi synthétique de 32 × 32 pixels. Le décodeur lit les images, les palettes, les deux retournements, la durée et les boucles. Il accepte 64 étapes et revient à l’icône fixe si la séquence est absente ou tronquée. Les illustrations de test ne sont pas liées aux exécutables de la console.

## Observations sous Azahar avec la version 2.0.0

| Essai | Résultat |
| --- | --- |
| 3DSX | Lancement et lecture du catalogue. L’hôte inconnu a déclenché la lecture seule. |
| 3DS / CCI | Démarrage avec l’ID `000400000EC76100`. Passage au français et à la palette Mangue. |
| CIA installé | Réglages retrouvés après redémarrage. Deux titres de 62,5 Kio ont disparu de la SD virtuelle. Le troisième titre et Octet ont conservé leur empreinte SHA-256. |
| Titre système fictif | L’entrée de démonstration `000400100EC77800` a affiché le triangle rouge. A + X est resté sans effet. L + R + X pendant cinq secondes a retiré uniquement cette entrée. Les deux titres TWL de test sont restés présents. |
| DSiWare | Les identifiants de test ont rejoint le bon onglet. Cette version d’Azahar ne fournit ni les bannières DS ni le quota TWL. Octet affiche alors un code TWL et « Espace inconnu ». |
| Capture | Certains enregistrements vidéo d’Azahar se sont mal terminés à la fermeture de l’application. Les journaux AM et les fichiers ont été contrôlés séparément. Les lancements et les réglages ont aussi été testés sans enregistrement. |

| Bilan du lot utilisateur | Avertissement système | Bilan du titre fictif |
| --- | --- | --- |
| ![Suppression de deux titres](azahar-bilan.png) | ![Confirmation dédiée](azahar-systeme.png) | ![Suppression du seul titre de test](azahar-systeme-bilan.png) |

Les permissions réelles, les sauvegardes, le rendu des bannières DSiWare, le quota TWL et le son du menu HOME restent à vérifier sur console physique.

## Catégories et contrôles

| Support | Catégories |
| --- | --- |
| SD, lot utilisateur | Applications `00040000`, démos `00040002`, mises à jour `0004000E`, DLC `0004008C` |
| NAND, lot utilisateur | DSiWare `00048004` |
| NAND, titre système individuel | `00040010`, `0004001B`, `00040030`, `0004009B`, `000400DB`, `00040130`, `00040138`, `00048005`, `0004800F` |

Les [catégories système](https://3dbrew.org/wiki/Title_list) incluent des micrologiciels, modules et données indispensables. **Les effacer peut rendre la console inutilisable.** La désinstallation ordinaire appelle `AM_DeleteUserTitle`. Un refus ne déclenche jamais une seconde tentative avec `AM_DeleteTitle`, réservé à l’avertissement individuel.

Avant chaque demande, Octet revérifie l’hôte, le support, l’ID, la taille, le type et la version. Le bilan ne confirme un effacement qu’après une nouvelle énumération complète des identifiants du support.

| Code local | Signification |
| --- | --- |
| `0x0C7E0001` | Inventaire incomplet, doublon ou plus de 2 048 entrées par support |
| `0x0C7E0002` | Fiche modifiée depuis la sélection |
| `0x0C7E0003` | Titre protégé ou hôte différent |
| `0x0C7E0004` | Identité du programme indisponible |
| `0x0C7E0005` | Réponse de taille ou d’identifiant incohérente |
| `0x0C7E0006` | Carte SD absente |

Les autres codes proviennent des services de la console. Note l’ID et le code avant de quitter.

## Paquets

La compilation a utilisé devkitARM r68, libctru 2.7.0, makerom 0.19.0 avec le [correctif de version](BUILD.md) et bannertool 1.2.3. La commande `python3 tools/package.py --verify` vérifie les en-têtes, la version, l’identité du programme dans le CIA et le CCI, les fichiers ExeFS, les deux canaux du jingle, l’archive SD et les empreintes des fichiers distribués.
