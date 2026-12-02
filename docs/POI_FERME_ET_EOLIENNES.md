# Ferme et parc éolien

Ajouts introduits le 29 novembre 2026 et intégrés à la version 0.5.11 de Ça plane !. Documentation actualisée le 2 décembre 2026 ; le bilan de livraison figure dans les [notes de version](RELEASE_v0.5.11.md).

## Ferme et champ de blé

Le champ se situe au centre **X 600 / Y 875 m** et mesure **220 × 150 m**. Sur le côté ouest, une grange rouge à bordures blanches, portes croisées et toiture métallique reprend le style des références fournies. Une pompe éolienne métallique à nombreuses pales, une cour et des clôtures complètent le lieu.

Le couvert doré suit le relief. À proximité, environ 53 000 touffes d’épis texturés apportent du volume, des hauteurs variées et un mouvement léger lié au vent. Leurs géométries et textures sont réutilisées pour limiter la mémoire et le coût d’affichage. Les bandes simplifiées sont conservées pour la vue lointaine, comme demandé : elles sont invisibles à moins de 140 m de la caméra, puis remplacent progressivement les touffes entre 140 et 200 m. Les arbres, rochers et herbes ordinaires sont écartés du champ et des emprises aménagées ; les bois voisins restent présents.

La [texture source](../unreal/SimPlaneurUE/ArtSource/Wheat/wheat-clump.png) a été créée avec l’outil **imagegen intégré** ; le [prompt complet](../unreal/SimPlaneurUE/ArtSource/Wheat/prompt.txt) est conservé à côté. Le script `unreal/SimPlaneurUE/Scripts/build_wheat_materials.py` importe cette source dans Unreal et construit les deux matériaux, avec transparence découpée, variantes de teinte, mouvement du vent et raccord de distance.

La source thermique correspondant au champ est placée au centre du blé. Son chauffage est légèrement renforcé par rapport à la prairie et suit le modèle commun : naissance, croissance, détachement, dérive et dissipation, avec influence du soleil et des nuages. Ce n’est pas une ascendance permanente. La nuit ou avec l’activité thermique réglée à zéro, cette source cesse de porter. Pour l’essai, choisir un ciel dégagé en début d’après-midi avec les thermiques activés ; les bulles dérivent sous le vent du champ.

## Parc éolien

Les trois machines se trouvent sur un autre versant, à plus de 1,7 km de la ferme :

| Machine | X (m) | Y (m) |
| --- | ---: | ---: |
| Éolienne 1 | 950 | −850 |
| Éolienne 2 | 1 250 | −950 |
| Éolienne 3 | 1 600 | −950 |

Les espacements successifs sont d’environ **316 m et 350 m**. Les moyeux sont à **72 m** au-dessus des pieds et les rotors ont un diamètre de **70 m**. Les nacelles s’orientent avec le vent ; la vitesse de rotation varie progressivement. Les collisions des pales suivent leur géométrie mobile.

Les tours disposent de fondations et d’accès de maintenance. La piste relie les machines à une petite zone technique avec coffret électrique, clôture et signalétique. Les balises rouges sont synchronisées et deviennent visibles au crépuscule et la nuit.

Les bâtiments et les mâts rejoignent les obstacles du modèle d’air local. La rotation des pales est animée ; leur sillage aérodynamique propre n’est pas encore simulé.

## Visiter

Ouvrir **Carte → Sites**, puis **Visiter la ferme** ou **Visiter le parc éolien**. Les entrées portant le nom des lieux permettent de centrer la carte. La vue libre conserve ses commandes habituelles ; **F12** permet de rejoindre le sol. Le temps météo et les animations continuent pendant la visite, et sont suspendus dans les menus.

Ces ajouts sont du décor permanent du jeu. Les scénarios de preuve et leurs captures restent réservés au lancement explicite de développement avec `-SimSmoke -POIProof`.

## Validation de développement du 29 novembre 2026

Les 23 tests automatisés ciblés du 29 novembre passent : implantation et dégagement des POI, source thermique agricole, transport et continuité du champ d’air, obstacles et sélection des notes de mise à jour. Le champ conserve l’index spatial commun : il ne déclenche pas de recherche supplémentaire sur toute la vallée.

Le scénario graphique complet est passé : trois rotors et leurs espaces libres, contact du planeur avec les pales, collision de la grange, inscription au modèle d’air et absence d’arbres dans le champ. Il vérifie aussi les animations, leur pause dans les menus et les deux boutons de visite. L’option supplémentaire `-POIFarmOnly` permet de contrôler ensuite uniquement la ferme et ses captures.

Le contrôle ciblé final de la ferme est également passé. Le sol du blé, le gravier de la cour et le chemin suivent les triangles du terrain, avec des écarts constants de 2, 3 et 4 cm : aucune intersection détectée aux centres ou aux milieux des triangles. Les captures ont été revérifiées après cette correction. La compilation `SimPlaneurUEEditor Win64 Development` a réussi à cette étape, avant la préparation du paquet autonome 0.5.11.

Après l’amélioration du blé, compilation de développement et scénario `-SimSmoke -POIProof -POIWheatProof` réussis. Rendu vérifié à hauteur d’homme, en survol rapproché, dans la zone de transition et de loin ; aucune erreur de compilation des matériaux.

## Captures en jeu

Captures des essais de développement du 29 novembre 2026, dans Unreal Editor.

![Grange rouge](design/poi/farm-barn.png)

![Pompe éolienne métallique et grange](design/poi/farm-windpump.png)

![Champ de blé et ferme](design/poi/farm-wheat.png)

![Épis vus à hauteur du joueur](design/poi/wheat-ground.png)

![Touffes de blé en survol rapproché](design/poi/wheat-near.png)

![Transition vers le couvert distant](design/poi/wheat-approach.png)

![Parc de trois éoliennes](design/poi/wind-farm.png)

![Détail d’une éolienne](design/poi/wind-turbine.png)

![Carte et accès aux nouveaux lieux](design/poi/poi-map.png)

Le [contrôle du balisage à 20 h](design/poi/wind-farm-night.png) conserve l’exposition réelle du jeu : les trois feux rouges se détachent du paysage nocturne.
