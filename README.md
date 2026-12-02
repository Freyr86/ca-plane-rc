# Ça plane ! — simulateur de planeur RC

Prototype Windows de vol de pente sous Unreal Engine 5.8, avec moteur de vol C++ natif à 120 Hz. Le simulateur fonctionne sans service JSBSim externe.

**Bêta v0.5.11 : exploration, parcours et aérologie.** [Télécharger l’installeur Windows](https://github.com/Freyr86/ca-plane-rc/releases/tag/v0.5.11).

La mise à jour est accessible depuis les réglages du simulateur. Le contrôle de compatibilité au démarrage et le mode DirectX 11 réduit de la 0.5.10 sont conservés. [Notes de version](docs/RELEASE_v0.5.11.md) · [Captures et préparation du post communautaire](docs/communaute/v0.5.11/README.md).

## Nouveautés de la 0.5.11 — exploration, parcours et aérologie

Deux lieux s’ajoutent à l’exploration : une **ferme américaine**, avec champ de blé de 220 × 150 m, grange rouge et pompe éolienne métallique ; puis un **parc de trois éoliennes**, espacées de plus de 300 m, avec piste de maintenance et balises rouges nocturnes. Le blé possède une source thermique soumise au soleil et aux cycles de convection. Les lieux sont repérés sur la carte et accessibles par **Carte → Sites → Visiter**. [Emplacements, détails et captures](docs/POI_FERME_ET_EOLIENNES.md).

À proximité, le champ affiche des touffes d’épis texturés, aux hauteurs variées et animées par le vent. Les bandes simplifiées restent réservées à la vue lointaine, avec une transition progressive entre 140 et 200 m de la caméra.

Le menu de mise à jour conserve uniquement les notes de la version sélectionnée, même lorsque le texte publié contient l’historique des anciennes versions.

La vallée reçoit une faune peu nombreuse et quelques touches de flore : rencontres occasionnelles avec des chevreuils, chamois, canards et oiseaux, bouquets fleuris, jeunes pins et roselière. Les animaux changent d’emplacement dans leurs habitats, sans repères fixes sur la carte. La marche devient progressive, à **3,6 m/s**, et la course atteint **7,8 m/s** : vitesses augmentées de **20 %**. Le léger balancement latéral est plus perceptible et reste réglable dans **Réglages → Caméra à pied** ; le suivi en vol conserve une vue stable.

La **Carte** couleur représente désormais le décor actuel en vue du dessus, en plein écran, avec zoom, déplacement et une barre de commandes en bas. **Défis / courses** utilise la même carte et un panneau flottant à droite pour créer des parcours à zones cylindriques, les enregistrer et les voler dans l’ordre avec un chronomètre et un record personnel. **Échap** ou **Retour carte** ramène de l’éditeur à la carte, avec protection des modifications non enregistrées. [Mode d’emploi](docs/EXPLORATION_ET_PARCOURS.md).

Les zones de passage acceptent un rayon dès **5 m**. Chaque course conserve ses options d’affichage : repères visibles ou masqués en vol, cylindres transparents facultatifs, choix parmi huit couleurs et opacités séparées pour la zone à franchir et les autres zones à venir.

Les **thermiques** naissent, grossissent, se détachent, dérivent puis se dissipent. Leur cœur est irrégulier, entouré d’air descendant ; l’exposition du sol, les bois, le soleil et la hauteur des nuages modulent leur activité. Le vent tient aussi compte de l’abri des arbres et des bâtiments réellement présents, de leurs sillages et des recirculations sous le vent des crêtes. Ces effets alimentent la physique commune à tous les planeurs et le même champ d’air que les instruments et les filets de visualisation. [Modèle et limites](docs/AEROLOGIE.md).

Une télécabine relie **X 212, Y −2797** à **X 190, Y −3238**, sur environ 442 m horizontalement et 223 m de dénivelé. Les deux gares disposent de quais accessibles, d’un accueil, de bancs et de garde-corps. Six pylônes portent les câbles et une cabine fixe. Le relief est aménagé autour des gares et la végétation dégagée sous la ligne.

Dans **Carte**, les boutons **Gare de départ** et **Gare d’arrivée** ouvrent une vue libre de chaque gare. **F12** permet ensuite de rejoindre le sol. Cette première installation reste statique. [Détails et captures](docs/TELECABINE.md).

La gare haute dispose aussi d’un poste de vol : **05 · Sommet de la télécabine**, accessible dans **SITE DE VOL** ou par **Carte → Voler au sommet**. Une aire en herbe et un chemin la relient à la gare ; le départ fait face à la pente, sur le côté des câbles. Une manche à air indique le vent local.

## Nouveautés de la 0.5.9 — compatibilité, signalements et tutoriel APUS

Un lanceur vérifie Windows, le processeur, la mémoire et les fonctions DirectX réellement disponibles avant de démarrer le moteur. Il explique les incompatibilités et propose un mode **DirectX 11 · graphismes réduits** lorsque la configuration le permet. Le contrôle ne garantit pas la fluidité sur toutes les cartes.

Le bouton **Signaler un problème** est accessible depuis les réglages, le lanceur et le menu Démarrer de Windows. Le joueur relit son rapport avant l'envoi, sans créer de compte. Les signalements sont stockés dans Cloudflare D1 via Sites et leur contenu est réservé au responsable du projet.

Le **roulis du K3600** est corrigé : ses ailerons et leur trim sont désormais actifs indépendamment de la dérive. [Détails de la correction et référence du modèle](docs/reference-aircraft/K3600.md).

Le nouveau tutoriel **TUTO → Utiliser l’élastique** accompagne le lancement de l’**APUS** sur la piste en herbe : pose de l’ancrage, déroulage, accrochage, tension avec une jauge, lancement, largage, récupération et rangement. Les repères guident le joueur et une reprise est proposée après un crash. [Parcours et vérifications](docs/TUTORIEL_ELASTIQUE.md).

[Formulaire de signalement](https://ca-plane-assistance.endlessbow16.chatgpt.site/) · [Fonctionnement et vérifications](docs/COMPATIBILITE_ET_SIGNALEMENTS.md). Depuis la 0.5.8, la mise à jour est proposée dans les réglages du simulateur après sa publication GitHub.

[Dossier de préparation pour la communauté : nouveautés et captures](docs/communaute/v0.5.9/README.md).

## Nouveautés de la 0.5.8

Le réglage du point d’équilibre gagne une **vue de profil** : le nez s’abaisse lorsque le centrage avance et se relève lorsqu’il recule. Ce repère explique le déplacement par rapport au réglage d’origine ; il ne prédit pas l’assiette en vol. Les boutons **Avancer · nez** et **Reculer · queue** permettent un réglage au millimètre.

![Réglage du centrage avec vue de profil](docs/communaute/v0.5.8/centrage-reference.png)

La physique commune aux planeurs prend mieux en compte le décrochage de chaque demi-aile, les fortes incidences et les mouvements de rotation. Le Fox reçoit un travail supplémentaire sur l’empennage, les départs en vrille et leur récupération. Le Topy garde un décrochage doux, avec abaissement du nez et reprise de vitesse. Le centrage et le vol dos ont également fait l’objet de comparaisons à vitesse identique. Les essais numériques ne remplacent pas la validation par les pilotes de chaque modèle réel.

Trois niveaux de résistance sont disponibles : **Réaliste**, **Résistant** et **Indestructible**. Après un posé ou un choc, la caméra continue de suivre le planeur jusqu’à son immobilisation ; un déplacement volontaire du pilote permet de reprendre le regard libre.

Les **mises à jour intégrées** sont accessibles dans les réglages : recherche automatique au démarrage, téléchargement à la demande, vérification du fichier, puis **Installer et redémarrer** lorsque le planeur est récupéré. Les réglages sont conservés. Les utilisateurs de la 0.5.7 ou d’une version antérieure doivent installer cette 0.5.8 manuellement une première fois pour disposer de cette fonction.

[Captures et récapitulatif pour la communauté](docs/communaute/v0.5.8/README.md) · [Fonctionnement des mises à jour](docs/MISES_A_JOUR.md)

## Mon 1er vol

Depuis le menu principal, ouvrir **TUTO → Mon 1er vol**. Au chalet, une leçon interactive accompagne les premiers pas avec le Graupner Topy : rejoindre le départ, observer la manche à air, afficher les filets d’air, vérifier la direction et la profondeur, puis lancer le planeur.

L’objectif est de cumuler **2 min 30 de vol** dans une météo douce. Le vent diminue ensuite progressivement pour préparer l’atterrissage, puis le joueur rejoint son planeur pour le récupérer. Un posé un peu ferme avec des dégâts légers est accepté à cette étape : un conseil bienveillant accompagne la validation du tutoriel. En cas de crash ou de perte de vue prolongée, le raccourci de récupération permet de réessayer en conservant le temps de vol accumulé. Les messages suivent les touches attribuées dans les réglages.

Le Topy tolère mieux les atterrissages et le calcul des dégâts ne confond plus l’impulsion d’un rebond avec la vitesse d’arrivée au sol. Les réglages personnels de météo et de modèle sont restaurés en quittant le tutoriel.

[![Le Topy et le nouvel accès TUTO dans le menu](reports/unreal_prototype/galerie/topy-accueil-tuto.png)](reports/unreal_prototype/galerie/topy-accueil-tuto.png)

![La prairie du lac](reports/unreal_prototype/vallee-3d-sol.jpg)

### Les planeurs

| MDM-1 Fox · 7 m | Jonker JS-3 · 9 m |
| --- | --- |
| [![MDM-1 Fox en vol](reports/unreal_prototype/galerie/fox.jpg)](reports/unreal_prototype/galerie/fox.jpg) | [![Jonker JS-3 en vol](reports/unreal_prototype/galerie/js3.jpg)](reports/unreal_prototype/galerie/js3.jpg) |
| **Snipe 2 · 1,49 m** | **Flight-Composites Nubis · 5,95 m** |
| [![Snipe 2 en vol](reports/unreal_prototype/galerie/snipe.jpg)](reports/unreal_prototype/galerie/snipe.jpg) | [![Nubis dans le hangar](reports/unreal_prototype/galerie/nubis-hangar.png)](reports/unreal_prototype/galerie/nubis-hangar.png) |

### Du hangar au terrain

Choisissez votre planeur et votre site depuis le menu animé, puis retrouvez la vallée alpine et sa piste en herbe. Cliquez sur une capture pour l’agrandir.

| Menu d’accueil avec le Nubis | Piste en herbe du troisième site |
| --- | --- |
| [![Menu d’accueil de Ça plane !](reports/unreal_prototype/galerie/nubis-accueil.png)](reports/unreal_prototype/galerie/nubis-accueil.png) | [![Piste en herbe dans la vallée alpine](reports/unreal_prototype/galerie/site-03-piste.png)](reports/unreal_prototype/galerie/site-03-piste.png) |

### Nouveau site : le Belvédère du cirque

Décollez au bord du grand cirque de falaises, à quatre mètres du muret de pierres sèches. Le site dispose d’une table, de deux bancs et d’une manche à air, avec un passage dégagé vers la corniche.

[![Nouveau décollage au Belvédère du cirque](docs/design/creux-du-van/site-belvedere-proche-muret.png)](docs/design/creux-du-van/site-belvedere-proche-muret.png)

## Jouer

L’installateur Windows est proposé dans les [versions téléchargeables](https://github.com/Freyr86/ca-plane-rc/releases). Il contient le jeu autonome : Unreal Editor, Visual Studio et Git ne sont pas nécessaires pour jouer.

Le projet reste un prototype : les réglages physiques sont affinés par comparaison avec des vols réels, sans constituer une validation aérodynamique certifiée.

## Fonctionnalités

- Tutoriel interactif **Mon 1er vol**, au chalet avec le Topy, du déplacement à pied à la récupération après l’atterrissage.
- Tutoriel **Utiliser l’élastique**, sur la piste en herbe avec l’APUS, de l’installation au rangement de la ligne.
- Neuf appareils au hangar, du Snipe 2 de lancer main au Jonker JS-3 de 9 m. Le Flight-Composites Nubis de 5,95 m dispose de volets et d’aérofreins indépendants.
- Radio USB (notamment TX16S), affectations personnalisées et pilotage clavier.
- Masse, centrage avec silhouette interactive, force des commandes de −500 à +500 % par modèle.
- Vent relatif, thermiques, ascendances de relief, boussole et filets d’air.
- Météo réglable : nuages volumétriques, stratus de pente, averses locales, éclairs et tonnerre ; herbe et arbres animés par le vent.
- Vallée alpine procédurale, prairie en 3D, arbres, lac, nuages et collisions.
- Menu animé, réglages graphiques, noclip et choix du poste de pilotage.

## Commandes principales

| Action | Commande par défaut |
| --- | --- |
| Entrer/sortir du noclip | F12 |
| Se déplacer au sol, y compris pendant le vol | WASD / ZQSD / flèches |
| Regarder et orienter le lancer | Souris, avant lancer |
| Monter / descendre en noclip | Espace / Ctrl |
| Accélérer / régler la vitesse du noclip | Maj / molette |
| Lancer le planeur tenu en main | Espace |
| Récupérer le planeur immédiatement | F8 |
| Ranger / sortir / récupérer le planeur proche | F3 |
| Sélectionner l’élastique | F4 |
| Sélectionner le treuil | F1 |
| Installer / activer le parcours F3F | F9 |
| Ranger le parcours F3F près d’un pylône | Maj + F9 |
| Pendant la pose F3F : portes / côté de vol | G / F10 |
| Poser, accrocher ou détacher le matériel | E |
| Ranger l’installation près de ses extrémités | Maintenir E une seconde |
| Courir à pied, avec ou sans planeur | Maj |
| Carte / vario | F2 / F6 |
| Pilotage | Radio, ou touches distinctes affectées dans Périphériques |
| Changer de caméra en vol | F7 |
| Filets d’air | F5 |
| Menu | Échap |

En quittant le noclip, le pilote est placé au sol. Avant le lancer, la souris oriente le regard. Pendant le vol, la caméra suit automatiquement le planeur et le pilote peut continuer à marcher avec WASD / ZQSD / les flèches, relativement à la direction horizontale de la caméra. Les touches de marche sont réservées au déplacement : elles n'actionnent pas les gouvernes, même si une ancienne affectation les utilise. La radio reste indépendante ; pour piloter au clavier, affecter d'autres touches dans **Périphériques**.

La marche avance à 5,5 m/s et la course avec Maj à 16,25 m/s, soit +150 % par rapport aux vitesses initiales. Les contrôles du sol et des obstacles sont effectués par petits pas pour conserver les collisions pendant la course.

Pendant le vol, le déplacement est limité à **4,4 m/s**, soit 80 % de la marche normale, y compris avec Maj. Les mêmes contrôles du terrain, de l'eau et des obstacles s'appliquent. Les déplacements s'arrêtent dans le menu et pendant le lancer. Après un impact, marcher libère le suivi automatique du regard.

Les petites marches jusqu'à **55 cm** se franchissent à la montée comme à la descente, notamment au pied de l'escalier du chalet. Lorsqu'un rebord bloque le déplacement direct, le passage est vérifié en trois mouvements (montée, avance, descente), avec contrôle des collisions et de l'espace au-dessus du pilote. Les murs, plafonds trop bas et dénivelés plus importants restent bloquants.

Les instruments de vol (boussole, vent, vario, cadran de traction et état des dégâts) sont affichés à **70 %** de leur taille précédente, avec les mêmes formes, couleurs et positions d'ancrage. Le bandeau des touches conserve sa taille.

Le bandeau des touches reprend les couleurs du menu et des instruments, avec des icônes et un rail continu. Le bandeau et les astuces s’effacent progressivement : opacité de **50 % au repos**, en vol comme au sol, et **90 % pendant une interaction**. Après une touche de fonction, un lancement ou une interaction avec le matériel, ils restent lisibles pendant 2,5 secondes avant de s’atténuer. Marcher, regarder et piloter ne réactivent pas le bandeau.

La boussole reprend le cadran crème et les panneaux latéraux de la proposition « Instrument de vol », avec les polices du menu, des valeurs agrandies et un vario séparé. Les points cardinaux et les deux aiguilles de vent restent orientés selon la caméra. Le panneau d’instruments de diagnostic est masqué et conservé dans le code ; F1 sélectionne désormais le treuil.

## Météo et ambiance

Depuis **Échap → Météo**, choisir une ambiance : Dégagé, Éclaircies, Couvert, Brumeux, Stratus de pente, Averses locales ou Orage. L’heure déplace le soleil et module l’activité thermique. La force et la direction du vent, les thermiques et les turbulences restent réglables indépendamment. **Appliquer la météo** met à jour le monde et enregistre les réglages pour la prochaine session.

La **base des nuages** se règle de 80 à 2 500 m d’altitude : c’est une altitude par rapport au niveau de référence du monde, pas une hauteur au-dessus du pilote. La couverture nuageuse et l’intensité de pluie se règlent de 0 à 100 %. L’option de nuages bas ajoute des nappes au contact des reliefs, particulièrement visibles avec les ambiances Brumeux et Stratus de pente. La couverture à zéro retire les nuages, la pluie et les éclairs.

Les averses et les orages occupent des zones du monde qui dérivent lentement avec le vent : on peut quitter une averse et retrouver une zone sèche. Les rideaux de pluie se voient à distance ; les gouttes proches et le son de pluie suivent la position de la caméra, avec une transition progressive. En orage, les éclairs précèdent le tonnerre, dont le retard et l’atténuation dépendent de la distance. Le froissement de la végétation varie avec le vent, la proximité du sol et la densité des arbres. L’herbe et le feuillage bougent avec le vent ; leurs collisions restent stables.

Cette météo reste une simulation simplifiée pour le vol RC : les zones de pluie sont déterministes, le brouillard de pente est visuel et il n’y a pas de véritable calcul CFD de l’atmosphère. La pluie ne simule pas encore le mouillage des ailes ni son effet sur leurs performances. Les distances de rendu de l’herbe et des filets d’air ne limitent pas le champ de vent utilisé par le planeur.

![Éclaircies sur la vallée](docs/design/meteo/eclaircies.png)

[Stratus au cirque](docs/design/meteo/stratus-cirque.png) · [Averse locale](docs/design/meteo/averse-vallee.png) · [Éclair d’orage](docs/design/meteo/orage-eclair.png) · [Herbe au vent](docs/design/meteo/herbe-au-vent.png)

## Cirque des falaises

Le cirque inspiré du Creux du Van se trouve autour de **X 2680 / Y 1600 m**, au nord-est de la prairie. Son ouverture regarde le sud-ouest. Le repère « Cirque des falaises » est visible sur la carte F2. Les falaises calcaires, leurs contreforts et les langues d'éboulis entourent une combe boisée ; le plateau supérieur reste herbeux. Le relief se raccorde progressivement aux montagnes existantes dans un rayon de 1,1 km.

Le **site 04 — Belvédère du cirque**, sélectionnable dans le menu, place le pilote à **4 m du muret**, côté plateau, face à son ouverture principale. Le site a été rapproché de la corniche depuis son repère initial X 3037 / Y 2260 m. Deux bancs en bois se font face de chaque côté de la table, à côté du passage laissé libre pour le pilote ; la même manche à air animée que sur les autres sites complète le mobilier. Un muret de pierres sèches d'environ 75 cm suit la corniche, à deux mètres en retrait côté plateau. Des passages d'environ trois mètres permettent d'aller au-delà ; leurs abords sont dégagés des arbres. Le mobilier, le mât et le muret ont des collisions.

Le sol, les collisions et l'aérologie utilisent le même relief. La paroi est maillée à 1 m, le reste du secteur à 5 m, avec raccord au terrain extérieur de 25 m. Le secteur détaillé dispose de ses propres limites de rendu ; pierres et arbres sont instanciés, et les petits éléments disparaissent progressivement à distance. Les matériaux sont reconstruits par `unreal/SimPlaneurUE/Scripts/build_cirque_materials.py`. Le contrôle `simulation/launcher_unreal.ps1 --smoke --offscreen --cirque-proof` vérifie le sol, les raccords et le noclip, et produit quatre captures.

## Lancement à l’élastique

Choisir l’élastique avec F4 range le planeur et affiche un repère de pose. E pose l’ancrage. Marcher de 5 à 90 m, puis E fixe le point de départ. La ligne reste alors posée à cet endroit. E, ou la sortie du planeur avec F3 près du départ, accroche le planeur. La ligne peut être encore détendue au départ. On peut ensuite marcher ou courir avec Maj pour doser la tension et ajuster l’angle. Le cadran à aiguille affiche la force en newtons, avec une plage indicative en vert. Orienter le planeur vers l’ancrage puis lancer avec Espace. Le largage se fait automatiquement à la détente ou à 75° d’élévation de la ligne par rapport au sol. E permet aussi de larguer manuellement. La couleur de l’élastique et de sa ligne se choisit dans Réglages → Matériel de lancement et reste mémorisée.

Après l’atterrissage, rejoindre le planeur et le récupérer avec F3, revenir au repère de départ et refaire E pour repartir. Le dernier point de départ utilisé est enregistré à chaque lancement, avec l’ancrage, et restauré à la prochaine session. Un appui long sur E près de l’une des deux extrémités range l’installation entière. F8 permet de récupérer immédiatement le planeur en main. À l’atterrissage, le regard reste orienté vers le planeur lorsque la marche reprend.

Plusieurs installations peuvent rester dans le monde. F4 permet d’en préparer une nouvelle. À la validation de son point de départ, elle remplace les installations du même type dont l’ancrage se trouve dans un rayon horizontal de 500 m. Le plafond est de dix élastiques : un onzième retire le moins utilisé, compté par décollages effectifs ; à égalité, le moins récemment utilisé est retiré. Un message confirme l’installation et les remplacements. Annuler la pose conserve le matériel existant. Les positions, couleurs et compteurs sont sauvegardés ; l’ancienne installation unique est migrée automatiquement.

La carte F2 affiche les installations, les lignes et les points de départ au zoom rapproché. Les deux extrémités restent repérées au sol. Les treuils disposent de leur propre quota de dix installations et des mêmes règles de remplacement dans un rayon de 500 m.

La première version utilise un élastique simplifié dont la raideur est choisie selon la masse du planeur lors de l’installation. Il exerce une force au centre de masse. La ligne et les repères sont visuels.

## Entraînement F3F (v0.5.6)

**F9** active le F3F. Poser A avec **E**, rejoindre le repère de B à **100 m**, puis **E** confirme B. Pendant la pose, **G** choisit les portes virtuelles et **F10** inverse le côté de vol ; ces choix sont ensuite fixes. Les portes sont deux plans verticaux parallèles, perpendiculaires à la ligne A–B. Rejoindre le milieu, **E** prépare la manche et **Espace** lance à la main. Le chrono visible au centième, les dix branches, les bips et les pénalités de sécurité suivent les règles de parcours FAI. Le parcours est sauvegardé et visible sur la carte.

Le mode reste un entraînement solo, avec les aides du simulateur disponibles et sans classement officiel. [Commandes, référence FAI et limites détaillées](docs/F3F.md).

## Lancement au treuil

F1 range le planeur et sélectionne une nouvelle installation. E pose le treuil sur le repère au sol. Dérouler entre **40 et 400 m**, puis E pose le départ. E ou F3 près du départ accroche le planeur. On peut marcher et courir pour ajuster la position ; le départ effectivement utilisé est mémorisé au lancement. Orienter le planeur vers le treuil puis **Espace** démarre la traction progressive. Cabrez progressivement avec la profondeur pour monter ; **E** largue manuellement. Le crochet se libère aussi automatiquement à 75° d’élévation, lors d’une détente durable du câble ou en fin de treuillée.

Dans Réglages → Matériel de lancement, la puissance maximale se règle de **25 à 150 %**. Sans affectation supplémentaire, la traction démarre automatiquement à cette puissance. Pour la doser avec la radio, affecter **Puissance du treuil** à un axe ou un interrupteur dans Périphériques. Cette voie est indépendante des gaz moteur. Le cadran affiche la tension en newtons et la puissance commandée. Le tambour du treuil tourne pendant l’enroulement.

Après récupération du planeur, revenir au départ et accrocher pour recommencer. Maintenir E une seconde près de la machine ou du départ range toute l’installation. Positions, couleur et nombre de lancements sont conservés ; la carte F2 montre les treuils avec leur nom et leur ligne.

Cette première version simule un treuil direct, sans poulie de renvoi, dimensionné automatiquement selon la masse du planeur au décollage. La vitesse d’enroulement diminue avec la charge et un câble élastique transmet la force au centre de masse ; aucun pilote automatique ne commande le planeur. La position réelle du crochet et ses moments de tangage restent une simplification à affiner. La machine possède des collisions simples ; le câble est visuel et son trajet doit être dégagé au départ.

## Contacts et dommages

Au premier contact, le planeur conserve sa vitesse et sa rotation et passe à une simulation de corps rigide : glissade, rebond, basculement et chute jusqu'au repos. Les commandes et le moteur sont coupés pendant cette phase. Le planeur reste entier pour le moment.

Le HUD distingue **DÉGÂTS** (orange) et **CRASH** (rouge), dès l'impact. Les seuils initiaux utilisent la vitesse perpendiculaire à la surface : 2,5 m/s pour les dégâts, 6 m/s pour le crash ; un obstacle dur peut endommager dès 1,5 m/s. Un contact inversé endommage, un contact avec l'eau compte comme crash. Un choc secondaire peut aggraver l'état. Ces seuils restent à ajuster aux essais, les ruptures propres à chaque modèle viendront plus tard.

Une fois immobilisé, le planeur peut être récupéré ; F8 permet de le réinitialiser immédiatement. La récupération efface les dommages. Ouvrir le menu suspend le mouvement après impact.

Chaque fiche de vol contient une résistance structurelle `impact_resistance`, initialement estimée : Topy 0,70 ; K3600 1,00 ; VJX 1,35 ; Fox 1,15 ; JS-3 1,00 ; Snipe 0,80 ; LongBow 1,05 ; APUS 1,40 ; Nubis 1,10. Elle multiplie l'énergie d'impact tolérée à la masse de référence : les seuils de vitesse sont multipliés par la racine carrée de résistance × masse de référence / masse actuelle. L'ajout de poids augmente ainsi la fragilité à vitesse égale. Ces valeurs de gameplay ne sont pas des mesures constructeur.

## Développer depuis les sources

Prérequis : Windows 64 bits, Git avec **Git LFS**, Unreal Engine **5.8** (avec modèles et packs de fonctionnalités), Visual Studio 2022 Build Tools avec C++ et SDK Windows.

```powershell
git lfs install
git clone https://github.com/Freyr86/ca-plane-rc.git
cd ca-plane-rc
git lfs pull
.\Installer-Unreal.cmd
.\Lancer-Unreal.cmd
```

`Installer-Unreal.cmd` compile le projet et importe les planeurs depuis leurs FBX/textures. Les ressources ArchVis sont copiées depuis l’installation locale d’Unreal ; elles ne sont pas redistribuées comme sources dans ce dépôt. Le premier lancement peut prendre plusieurs minutes pour préparer les shaders.

Le guide détaillé est dans [unreal/SimPlaneurUE/README.md](unreal/SimPlaneurUE/README.md).

## Tests

```powershell
.\Lancer-Unreal.cmd --test-physics
.\Lancer-Unreal.cmd --smoke --offscreen --menu-proof
.\Lancer-Unreal.cmd --smoke --offscreen --bungee-proof
.\Lancer-Unreal.cmd --smoke --offscreen --weather-proof
```

Les tests couvrent la dynamique, le vent, les gains de commande, le lancer, les menus, le changement de site et la marche avant lancement. Les journaux et captures restent dans les dossiers locaux ignorés par Git.

La preuve météo parcourt les éclaircies, les stratus, une averse et une zone sèche, l’orage, le vent dans l’herbe et le menu. Elle vérifie également le mélange sonore local et produit dix captures. Les ressources météo se régénèrent avec les scripts Unreal Python `build_weather_materials.py`, `build_weather_audio.py` et `build_vegetation_wind.py`, dans `unreal/SimPlaneurUE/Scripts/`. Les sons sont synthétisés par le projet. Les nuages utilisent une instance dynamique du [matériau volumétrique fourni par Unreal](https://dev.epicgames.com/documentation/en-us/unreal-engine/volumetric-cloud-material-in-unreal-engine).

## Organisation

- `unreal/SimPlaneurUE/Source/` : simulation, radio, rendu procédural et interface C++.
- `unreal/SimPlaneurUE/Content/FlightModels/` : paramètres physiques JSON.
- `unreal/SimPlaneurUE/SourceAssets/` : modèles et textures sources, gérés avec Git LFS.
- `simulation/` : lanceurs, outils et bancs de comparaison.
- `packaging/` : fabrication de l’installateur Windows.
- `game/`, `models/`, `tests/` : prototype historique Godot/JSBSim et tests associés.
- `docs/`, `reports/` : décisions, hypothèses et résultats de validation.

## Ressources

Les sources du décor sont documentées dans [SOURCES.md](unreal/SimPlaneurUE/SourceAssets/Meadow/SOURCES.md). Les visuels du Topy et du K3600 proviennent d’exports Meshy. Le Nubis a été redessiné d’après les dimensions et les photos du constructeur. Sa fiche distingue les mesures publiées des réglages estimés pour le simulateur. [Références du Nubis](docs/reference-aircraft/NUBIS.md)

Unreal Engine et les ressources tierces conservent leurs conditions propres ; la visibilité publique du dépôt ne constitue pas une licence générale de redistribution de ces éléments.
