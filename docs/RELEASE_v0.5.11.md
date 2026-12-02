# Ça plane ! 0.5.11 — exploration, parcours et aérologie

**Bêta 0.5.11 du 2 décembre 2026.**

La 0.5.11 ajoute des lieux à explorer, une carte plein écran et un éditeur pour créer ses propres défis. En vol, les thermiques évoluent dans le temps et le décor influence davantage le vent local.

## De nouveaux lieux dans la vallée

- **La télécabine et son site de vol au sommet.** Deux gares aménagées, six pylônes, les câbles et une cabine fixe complètent le paysage. Le site **05 · Sommet de la télécabine** dispose d’une aire de décollage à la pente, d’un chemin, d’une manche à air et d’un banc. Cette première installation est statique : le trajet à bord n’est pas encore proposé.
- **La ferme et son champ de blé.** Une grange rouge de style américain, une pompe éolienne métallique animée, une cour et des clôtures bordent le champ. De près, les épis détaillés bougent légèrement avec le vent ; le rendu simplifié prend progressivement le relais au loin. Le champ possède une source thermique soumise au soleil, à la météo et aux cycles de convection.
- **Un parc de trois éoliennes.** Les machines, espacées de plus de 300 m, s’orientent et tournent selon le vent. Des pistes de maintenance, une zone technique et des balises rouges nocturnes complètent le site.
- **Une nature plus présente.** Chevreuils, chamois, canards et oiseaux apparaissent occasionnellement dans leurs habitats. Fleurs, jeunes pins et roselière enrichissent le décor par petites touches. Les animaux n’ont pas de position fixe ni de repère de localisation sur la carte.

Pour explorer ces lieux, ouvrir **Carte → Sites**. **Visiter la ferme**, **Visiter le parc éolien** et les visites des gares ouvrent une vue libre ; **F12** permet ensuite de rejoindre le sol. **Voler au sommet** donne directement accès au nouveau départ.

## Une carte plein écran et des défis à créer

La carte couleur représente le décor de la session vu du dessus : relief, arbres, lac, bâtiments et installations. Elle est zoomable, déplaçable et accessible par **F2**, avec une barre d’outils en bas.

Depuis **Carte → Défis / courses**, créer un parcours en posant ses zones de passage, puis l’enregistrer et le voler dans l’ordre avec chronomètre et record personnel. L’éditeur permet de déplacer ou réordonner les zones, de choisir leur rayon dès **5 m** et de régler leur plafond.

Les repères en vol peuvent être affichés ou masqués. Les cylindres transparents proposent huit couleurs et deux opacités séparées : **la zone à franchir** et **les autres zones à venir**. Les zones déjà franchies disparaissent. Les parcours et les records sont conservés localement.

## Des thermiques et un vent local plus variés

Les thermiques naissent, grandissent, se détachent du sol, dérivent puis se dissipent. Leur activité dépend notamment du soleil, du relief, des bois et des nuages. Leur cœur se déforme et s’accompagne d’une zone d’air descendant : une même position ne porte donc plus en permanence.

Les arbres et les bâtiments créent des abris et des sillages. Des recirculations et des fluctuations peuvent aussi apparaître sous le vent des crêtes, tout en conservant l’ascendance sur la face exposée de la pente.

Ce champ d’air est commun à tous les planeurs, aux instruments et aux filets de visualisation. Les réglages **Thermiques** et **Turbulence** restent disponibles. Il s’agit d’un modèle de simulation à affiner avec les retours des pilotes ; le sillage propre aux rotors des grandes éoliennes n’est pas encore calculé.

## Déplacement et mises à jour

La marche et la course gagnent **20 %** de vitesse, avec des départs et des arrêts progressifs. Le balancement de la caméra à pied reste réglable dans **Réglages → Caméra à pied** : **Fixe**, **Discrète** ou **Naturelle**.

Le menu de mise à jour affiche uniquement les notes de la version proposée, même lorsque le texte de publication contient l’historique de plusieurs versions.

## Installer la version

Depuis une version **0.5.8 ou plus récente**, ouvrir **Réglages → Mises à jour du simulateur**, télécharger la mise à jour puis choisir **Installer et redémarrer**, planeur récupéré. La recherche peut aussi se faire automatiquement au démarrage ; le téléchargement et l’installation restent à la demande du joueur.

Depuis la 0.5.7 ou une version antérieure, télécharger manuellement l’installateur une première fois.

- [Page de la release 0.5.11](https://github.com/Freyr86/ca-plane-rc/releases/tag/v0.5.11)
- [Installateur Windows — CaPlaneRC-0.5.11-Windows-Setup.exe](https://github.com/Freyr86/ca-plane-rc/releases/download/v0.5.11/CaPlaneRC-0.5.11-Windows-Setup.exe)

Le lanceur de compatibilité, le mode DirectX 11 réduit et le signalement de problèmes sans compte restent disponibles. Ils proviennent des versions précédentes.

## Vérification du paquet final

Contrôles du 2 décembre 2026 sur le candidat final : compilation Unreal Editor et jeu autonome réussie ; **74 tests automatisés réussis** après correction du matériau et des données de texture du blé créé en jeu.

Les cinq parcours autonomes **GondolaProof** (20 étapes, dont le site de vol au sommet), **ExplorationProof**, **ChallengeVisualProof**, **POIProof** et **POIWheatProof** sont réussis, sans erreur détectée ni capture manquante. Ils couvrent les accès, collisions, animations, carte, parcours, cylindres et rendu proche/lointain du blé. Sur les 28 captures produites, 13 ont été inspectées visuellement.

L’installateur contient **433 872 617 octets**. Son empreinte SHA256 est `69145176867fce94b1a49db9eb0085ae70d55d978ac7116d59413f882bcf35e1`.

Installation isolée vérifiée par comparaison des empreintes des fichiers ; démarrage via le lanceur en **DirectX 11 pendant 185 secondes**, préférences conservées ; parcours des menus en **DirectX 12 réussi jusqu’à l’étape 69**. Les installations de test ont été désinstallées. La dernière adaptation concerne uniquement le test des menus : la météo reste active en vue libre et se met en pause dans le menu, comme prévu pour le décor animé.

## Détails et captures

- [Explorer la vallée et créer un parcours](https://github.com/Freyr86/ca-plane-rc/blob/v0.5.11/docs/EXPLORATION_ET_PARCOURS.md)
- [Télécabine et site de vol au sommet](https://github.com/Freyr86/ca-plane-rc/blob/v0.5.11/docs/TELECABINE.md)
- [Ferme, blé et parc éolien](https://github.com/Freyr86/ca-plane-rc/blob/v0.5.11/docs/POI_FERME_ET_EOLIENNES.md)
- [Modèle d’aérologie et essais](https://github.com/Freyr86/ca-plane-rc/blob/v0.5.11/docs/AEROLOGIE.md)
- [Dossier de préparation communautaire](https://github.com/Freyr86/ca-plane-rc/blob/v0.5.11/docs/communaute/v0.5.11/README.md)
