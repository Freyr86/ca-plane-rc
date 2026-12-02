# Aérologie — thermiques et vent local

Évolutions introduites le 26 novembre 2026 et intégrées à la version 0.5.11 de Ça plane !. Elles remplacent les ascendances permanentes à pulsation régulière et ajoutent les abris du décor. Documentation actualisée le 2 décembre 2026 ; le bilan de livraison figure dans les [notes de version](RELEASE_v0.5.11.md).

## Ce qui change en vol

- Une même zone ne porte plus en permanence. Les sources terrestres émettent des thermiques avec des intervalles, des forces et des durées variés : naissance, alimentation par le sol, détachement, montée puis dissipation.
- Les colonnes s’inclinent avec le vent. Après détachement, le volume ascendant continue de monter et de dériver ; sa partie basse cesse progressivement de porter. Il faut suivre l’ascendance au fil du temps.
- Les cœurs ne sont plus parfaitement circulaires ni immobiles. Ils se déforment doucement et sont entourés d’une zone de compensation descendante. Des fluctuations convectives existent aussi lorsque le vent général est nul.
- Une forêt laisse passer une partie du vent ; un bâtiment plein l’arrête davantage. Le déficit et le sillage dépendent de leur taille, de la direction du vent, de la hauteur et de la distance. La face exposée d’une pente conserve son ascendance ; derrière une crête, des zones abritées, des recirculations et des fluctuations peuvent apparaître.

Les réglages **Thermiques** et **Turbulence** restent utilisables. Mettre la turbulence à zéro supprime les fluctuations, mais conserve l’abri et la déviation moyenne de l’air. Mettre les thermiques à zéro conserve le vent de pente et les sillages mécaniques. Les nouveaux calculs sont communs au Topy, au Fox, au F3F et aux autres modèles : aucune poussée ni rotation spéciale n’est ajoutée directement à un planeur.

## Construction du modèle

Les sources de chaleur occupent une grille terrestre fixe de 450 m, avec une position décalée à l’intérieur de chaque cellule. Leurs émissions changent d’un cycle à l’autre. Elles restent reproductibles à météo et temps identiques, y compris lorsque les filets d’air interrogent le passé. Le champ ne dépend ni de la caméra, ni de l’ordre des appels, ni de la cadence d’affichage.

Le chauffage tient compte de la hauteur du soleil, de l’orientation locale de la pente et du couvert forestier. Le lac n’émet pas de thermique solaire. Une profondeur de mélange approximative limite la convection ; en conditions nuageuses, la base des nuages est interprétée comme une altitude absolue, et non comme une hauteur ajoutée à chaque versant. Le profil comprend un cœur ascendant et une couronne descendante ; sa compensation est approximative après déformation et limitation spatiale.

Les arbres réellement placés dans la scène sont regroupés en cellules de 25 m pour éviter de cumuler un sillage complet par tronc. Les enveloppes des chalets, de l’abri de piste, des bureaux des gares et de la cabine alimentent les obstacles solides. Le quai ouvert et les câbles ne deviennent pas des murs invisibles. Un index spatial limite les recherches aux obstacles voisins. La structure est préparée au chargement de la scène, puis retirée à sa fermeture.

Le relief est analysé à trois échelles pour détecter une crête en amont. L’abri, la circulation moyenne et les fluctuations sont calculés séparément du vent de pente existant. Un cache interpolé fournit les profils larges ; la garde au sol reste calculée sur le relief exact. Les transitions et les limites des sillages sont progressives pour éviter un coup de roulis artificiel lorsqu’une aile franchit une frontière de calcul.

Le moteur échantillonne l’air au centre et aux deux extrémités des ailes à 120 Hz. Les différences gauche/droite passent par le modèle aérodynamique existant. Le variomètre, les diagnostics de vent et la visualisation de l’air utilisent ce même champ.

## Validation du 26 novembre 2026

Compilation **Editor Win64 Development** réussie. Les **18 tests ciblés** passent : cycle et détachement, dérive, compensation descendante, convection sans vent, arrêt nocturne, absence de source sur le lac, plafond absolu des nuages, continuité spatiale et temporelle, lecture du passé, porosité, inversion des sillages, recirculation, transmission aux ailes, sauvegarde météo et absence de régression du vent de pente.

| Vérification | Résultat mesuré |
| --- | --- |
| Orbite de 30 m à 7,5 m/s dans un thermique mature, sans vent | Portance moyenne de l’air **1,387 m/s**, minimum **0,965 m/s** sur le tour |
| Traversée de 14 s avec le Topy, deux départs à même vitesse relative | Jusqu’à **24,89 m** de gain par rapport au même vol sans ascendance ; incidence maximale **4,19°** |
| Face exposée du site initial, 20 m au-dessus du sol | Ascendance moyenne **2,107 m/s** ; gain d’altitude et d’énergie conservé pour le Topy et le K3600, à deux centrages pour ce dernier |
| Continuité du champ météo par défaut | Écart maximal **0,00470 m/s** sur 4 cm et **0,00160 m/s** sur 20 ms dans la grille testée |
| Gradient de sillage entre les ailes | Différence verticale **0,03104 m/s** ; effet mesurable sur le roulis via la physique existante |

Ces valeurs caractérisent les scénarios déterministes testés ; elles ne garantissent pas la même ascendance partout ou à tout instant. Le test de traversée utilise désormais une émission identifiée et mature, car l'ancienne position de départ ne contient plus un thermique permanent. Les seuils de portance et de gain d'altitude ont été conservés.

La preuve de chargement de la scène complète, **sans rendu**, passe : **77 405 arbres**, regroupés en **18 234 cellules forestières**, et **6 enveloppes solides**. Un sillage mesurable est trouvé pour **17 709 cellules** et les **6 structures**, avec les points sous le terrain écartés du contrôle. Préparation du registre : **28,63 ms**. Sur 24 000 échantillons répartis dans le décor, le coût moyen complet est de **8,24 µs par échantillon** sur la machine de développement.

Cela représente environ **2,97 ms de calcul cumulées par seconde** pour les trois points du planeur à 120 Hz. Un budget de 960 échantillons par seconde, incluant des appels supplémentaires pour les instruments et les filets d’air, représente **7,91 ms par seconde**. Ce benchmark du calcul d’air ne mesure pas les performances du rendu ni les FPS du jeu complet.

Journaux des essais du 26 novembre 2026 : `work/aerology-build.log`, `work/aerology-tests-final.log` et `work/aerology-scene-proof.log`. Ces essais de développement ont été réalisés avec des profils isolés ; les mesures ci-dessus décrivent cette étape, avant la préparation de la livraison 0.5.11.

## Limites et références

Il s’agit d’un modèle analytique destiné au vol RC, avec des coefficients réglables et un coût borné. Ce n’est pas une simulation CFD de la vallée. Il ne calcule pas une température de sol complète, une atmosphère humide tridimensionnelle, la fusion entre thermiques ou l’ensemble des ondes de montagne. Modifier instantanément la météo reconstruit le champ correspondant aux nouveaux réglages ; aucune histoire météorologique complète n’est conservée. Le ressenti et les intensités restent à confronter aux essais des pilotes.

La structure des profils et la distinction entre approximation et validation s’appuient notamment sur le [modèle de thermiques NASA d’Allen](https://ntrs.nasa.gov/api/citations/20060004052/downloads/20060004052.pdf). Les phénomènes de pente et les turbulences mécaniques sont décrits dans le [chapitre météo du manuel planeur FAA](https://www.faa.gov/regulations_policies/handbooks_manuals/aviation/glider_handbook/gfh_chapter_9.pdf). Les [mesures de Bolund](https://link.springer.com/article/10.1007/s10546-011-9636-y) illustrent la séparation et la recirculation derrière un relief raide. Ces références motivent les phénomènes représentés ; elles ne constituent pas une validation des coefficients de ce simulateur.
