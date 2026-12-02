# Télécabine fixe

Installation introduite le 23 novembre 2026 et intégrée à la version 0.5.11 de Ça plane !. Documentation actualisée le 2 décembre 2026.

Les résultats datés ci-dessous retracent les essais de développement. Le bilan de livraison figure dans les [notes de version 0.5.11](RELEASE_v0.5.11.md).

## Visiter

Ouvrir **Carte** depuis le menu, ou avec **F2** en jeu, puis choisir **Gare de départ** ou **Gare d’arrivée**. Le déplacement commence en vue libre ; **F12** ramène le pilote au sol à cet endroit. La visite ne change pas le poste sélectionné.

Pour partir en vol, sélectionner **05 · Sommet de la télécabine** dans **SITE DE VOL**, ou cliquer sur **Carte → Voler au sommet**. Le pilote rejoint directement l’aire de décollage, planeur en main et orienté vers la pente.

| Repère | Coordonnées en mètres |
| --- | --- |
| Gare de départ / aval | X 212, Y −2797 |
| Gare d’arrivée / amont | X 190, Y −3238 |
| Distance horizontale | 441,55 m |
| Dénivelé entre gares | environ 222,7 m |

## Aménagement

Les deux gares comprennent un quai de 20 × 16 m, un auvent, une poulie de retour, un moteur, un petit accueil en bois, des vitrages, des bancs, une corbeille, des garde-corps et deux accès à pied. Les fondations rejoignent le terrain, aplani et raccordé progressivement au relief autour des gares.

Six pylônes métalliques portent la ligne, avec socles, échelles, traverses et trains de galets. Deux portiques maintiennent les câbles horizontaux à l’entrée des gares. Les deux brins suivent une courbe fléchie entre chaque support et se rejoignent autour des poulies.

Une cabine corail et ivoire est suspendue au milieu de la ligne, avec coque octogonale, vitrage bleu, portes, suspente et pince. La cabine, les câbles et les mécanismes sont **fixes**. Cette version ne propose pas encore de trajet à bord.

Les gares, les pylônes, la cabine et les câbles ont des collisions. Les quais sont praticables. Les arbres sont écartés des gares et du couloir de la ligne ; l’herbe ne traverse pas les plateformes ni les socles.

## Poste de vol au sommet

Le cinquième site se situe vers **X 166,9 m, Y −3219,8 m**, à côté de la gare haute. L’aire de préparation et son axe de lancer sont décalés de 24 m par rapport à la ligne. Le pilote regarde vers la descente, au cap d’environ 87°. Un chemin rejoint l’accès latéral de la gare.

L’aire en herbe courte laisse la place aux grands planeurs. La manche à air utilise le vent local du simulateur et réagit aux changements météo ; son mât et le panneau du site sont placés à l’écart du lancer. Les réglages météo restent ceux du joueur : observer la manche avant le départ.

Un banc en bois avec dossier est installé près de la manche à air, face à la vallée et en dehors du couloir de décollage. Son assise est horizontale et ses quatre pieds suivent le relief ; l’herbe est dégagée sous le banc.

## Vérification technique

Le terrain utilise un maillage de 2,5 m autour de la ligne, raccordé exactement aux triangles de 25 m du paysage. Les hauteurs des pylônes sont calculées sur ce sol triangulé ; la vérification porte sur toute l’enveloppe d’une cabine le long des deux brins. La garde au sol visée hors gares est d’au moins 3,5 m.

- `SimPlaneur.World.GondolaRoute` : implantation, continuité des deux brins, six pylônes, guides sous les auvents et dégagement de l’enveloppe.
- `SimPlaneur.World.GondolaGrading` : quais horizontaux, masques de végétation, raccords et relief extérieur préservé.
- `-SimSmoke -GondolaProof` : traces sur le terrain réellement construit, raccords sans superposition, marche sur les deux quais, collisions des pylônes et de la cabine, passage d’un planeur contre la cabine, accès par les boutons de la carte et captures du rendu.

Lors de la première validation du 23 novembre 2026 dans Unreal, les deux tests automatisés et les 15 étapes du parcours en jeu ont réussi. Les retouches suivantes portaient sur le cadrage de la vue d’ensemble, la hauteur de la carte et la fermeture du petit jour sous le toit de l’accueil. Elles avaient été compilées dans l’éditeur ; cette étape ne couvrait pas encore la validation du paquet autonome.

Lors de l’ajout du poste de vol, la compilation dans Unreal Editor a réussi (journal `work/gondola-summit-editor-build.log`). Le test `SimPlaneur.World.GondolaLaunch` et les étapes 15 à 19 du parcours `GondolaProof` ont été préparés pour vérifier l’aire, le dégagement d’un planeur de 9 m, le chemin depuis la gare, les accès du menu et la manche à air. Ce journal de compilation ne constitue pas le bilan final de leur exécution en jeu autonome.

Validation autonome du 2 décembre 2026 : les 20 étapes de `GondolaProof` réussissent, y compris l’aire du sommet, le dégagement de 9 m, l’accès depuis la gare et la carte, le sélecteur de sites et la manche à air. Aucun échec ni erreur de rendu détecté. Les trois tests automatisés de la télécabine passent dans la suite complète de 74 tests. [Captures du paquet final](communaute/v0.5.11/README.md).

## Captures

Les captures de la première validation du 23 novembre 2026 dans Unreal Editor sont conservées dans `design/telecabine/`. Elles précèdent l’ajout du poste de vol au sommet.

![Gare de départ](design/telecabine/gondola-01-depart.png)

![Gare d’arrivée](design/telecabine/gondola-02-arrivee.png)

![Vue de la ligne](design/telecabine/gondola-03-ligne.png)

![Cabine fixe](design/telecabine/gondola-04-cabine.png)
