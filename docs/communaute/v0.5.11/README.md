# Préparation communautaire — Ça plane ! 0.5.11

Dossier préparé le **2 décembre 2026** pour la partie Communautaire, à la demande de Ludovic. Le texte proposé ci-dessous est un brouillon à adapter pour le post.

## État de diffusion

**Bêta 0.5.11 — dossier de publication du 2 décembre 2026.** Le post reste un brouillon à relire et valider par Ludovic.

| Élément | Référence |
| --- | --- |
| Version | **0.5.11** |
| Release GitHub | [v0.5.11](https://github.com/Freyr86/ca-plane-rc/releases/tag/v0.5.11) |
| Installateur | **CaPlaneRC-0.5.11-Windows-Setup.exe** |
| Taille de l’installateur construit | **433 872 617 octets** |
| SHA-256 | `69145176867fce94b1a49db9eb0085ae70d55d978ac7116d59413f882bcf35e1` |
| Téléchargement direct | [Installateur Windows](https://github.com/Freyr86/ca-plane-rc/releases/download/v0.5.11/CaPlaneRC-0.5.11-Windows-Setup.exe) |
| Notes détaillées | [Notes de version 0.5.11](../../RELEASE_v0.5.11.md) |

Validation du **2 décembre 2026** : les **74 tests SimPlaneur passent après les correctifs**, ainsi que les **cinq scénarios autonomes** : `Gondola` (**20 étapes**), `Exploration`, `ChallengeVisual`, `POI` complet et `POIWheat`. Ces scénarios terminent avec **0 erreur et 0 capture manquante**. L’installation est vérifiée par comparaison des empreintes. Le démarrage DirectX 11 passe après 185 secondes avec les préférences conservées ; le parcours DirectX 12 atteint l’étape 69 avec succès. Les installations de test sont désinstallées. La dernière adaptation touche uniquement l’attente du test des menus concernant la météo en vue libre.

Les neuf captures de ce dossier proviennent de ces essais du **jeu autonome final, le 2 décembre 2026**.

## Angle du post

**Une vallée à explorer et des parcours à inventer.** Mettre d’abord en avant le champ de blé, les nouveaux lieux et l’éditeur de défis, puis expliquer en une phrase le travail sur les thermiques. Les captures montrent mieux ces ajouts qu’une longue liste de paramètres techniques.

## Proposition de post — à valider par Ludovic

**Ça plane ! 0.5.11 est disponible !**

La vallée s’enrichit : une ferme avec sa grange rouge, sa pompe éolienne et son champ de blé, un parc de trois grandes éoliennes et une télécabine fixe avec un nouveau site de vol au sommet. Quelques rencontres avec la faune et des touches de végétation donnent aussi davantage envie de se promener.

La carte passe en plein écran et permet de créer vos propres défis : posez vos zones de passage, choisissez leurs dimensions et leur affichage, puis lancez-vous avec le chronomètre et votre record personnel. Les cylindres peuvent être colorés, transparents ou masqués, avec une opacité différente pour la prochaine zone.

En vol, les thermiques naissent, se déplacent et disparaissent ; les arbres, bâtiments et crêtes influencent le vent local. Le champ de blé peut lui aussi déclencher des thermiques lorsque les conditions s’y prêtent.

**Pour mettre à jour : Réglages → Mises à jour du simulateur**, puis télécharger et installer la nouvelle version. Cette fonction existe depuis la 0.5.8. Pour une première installation ou une version plus ancienne, utilisez l’installateur Windows de la [release officielle](https://github.com/Freyr86/ca-plane-rc/releases/tag/v0.5.11).

À vous d’explorer, de tracer vos parcours et de partager vos retours de vol !

## Captures à utiliser

Pour un post court, choisir **trois images** : le blé de près, la grange et l’éditeur. Pour un carrousel plus long, ajouter le site de vol au sommet, les cylindres en vol et le parc éolien. Les neuf fichiers ci-dessous sont conservés directement dans ce dossier.

| Capture | Légende proposée | Origine |
| --- | --- | --- |
| [Blé à hauteur du joueur](wheat-ground.png) | Des épis détaillés près du pilote, avec un mouvement léger lié au vent. | Jeu autonome, POIWheat, 2 décembre |
| [Approche du champ de blé](wheat-approach.png) | Le champ accompagne le relief et se découvre aussi en survol rapproché. | Jeu autonome, POIWheat, 2 décembre |
| [Grange rouge et pompe éolienne](farm-windpump.png) | Une nouvelle ferme à découvrir depuis la carte. | Jeu autonome, POI, 2 décembre |
| [Parc éolien](wind-farm.png) | Trois grandes éoliennes espacées, animées par le vent. | Jeu autonome, POI, 2 décembre |
| [Éditeur et réglages d’affichage](course-display-settings.png) | Créez vos parcours et distinguez la prochaine zone grâce aux couleurs et aux opacités. | Jeu autonome, ChallengeVisual, 2 décembre |
| [Cylindres transparents en jeu](course-transparent-cylinders.png) | Des zones de passage visibles ou discrètes, selon votre choix. | Jeu autonome, ChallengeVisual, 2 décembre |
| [Gare d’arrivée de la télécabine](gondola-arrivee.png) | Une gare haute aménagée pour explorer le versant. | Jeu autonome, Gondola, 2 décembre |
| [Site de vol au sommet](gondola-site-vol.png) | Un nouveau départ de pente près de la gare haute, avec manche à air et banc. | Jeu autonome, Gondola, 2 décembre |
| [Carte couleur plein écran](map-fullscreen.png) | Retrouvez les sites de vol et les lieux à explorer depuis la carte. | Jeu autonome, Exploration, 2 décembre |

![Blé à hauteur du joueur](wheat-ground.png)

![Grange rouge et pompe éolienne](farm-windpump.png)

![Éditeur de parcours : couleur et opacités](course-display-settings.png)

## Informations à garder exactes

- **Télécabine :** installation fixe dans cette première version, sans trajet à bord. Le départ de vol au sommet est accessible directement depuis le menu et la carte.
- **Défis :** parcours et records personnels enregistrés localement. L’éditeur ne constitue pas un mode multijoueur ni un classement en ligne.
- **Thermiques :** phénomène variable lié aux conditions, et non une ascendance garantie en continu au-dessus du champ. Le travail sur l’air est commun à tous les planeurs ; le modèle reste à affiner avec les retours des pilotes.
- **Éoliennes :** rotation, orientation, collisions et balisage sont présents ; leur sillage aérodynamique de rotor n’est pas encore simulé.
- **Faune :** rencontres occasionnelles à emplacement variable, sans repères fixes sur la carte.
- **Blé :** les bandes simplifiées sont conservées au loin ; elles s’effacent près de la caméra au profit des touffes détaillées, avec un raccord progressif entre environ 140 et 200 m.
- **Mise à jour intégrée :** déjà présente depuis la 0.5.8. La nouveauté de la 0.5.11 est l’affichage limité aux notes de la version proposée.

## Éléments déjà livrés auparavant

La vue de profil du centrage, les travaux sur le décrochage et le Fox, les trois niveaux de résistance et le suivi caméra jusqu’à l’arrêt appartiennent à la **0.5.8**. Le lanceur de compatibilité, le signalement sans compte, le correctif du roulis du K3600 et le tutoriel APUS à l’élastique appartiennent à la **0.5.9**. Le renforcement du mode DirectX 11 réduit et les correctifs de sélection des versions suffixées appartiennent à la **0.5.10**. Ils peuvent être rappelés, mais ne doivent pas devenir les annonces principales de cette version.

## Références du projet

- [Fonctionnement de la carte, des parcours et de la marche](../../EXPLORATION_ET_PARCOURS.md)
- [Télécabine et site de vol au sommet](../../TELECABINE.md)
- [Ferme, blé et parc éolien](../../POI_FERME_ET_EOLIENNES.md)
- [Aérologie : changements, validation et limites](../../AEROLOGIE.md)
- [Fonctionnement des mises à jour intégrées](../../MISES_A_JOUR.md)
