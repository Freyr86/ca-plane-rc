# Explorer la vallée et créer un parcours

Fonctions intégrées à la version 0.5.11 de Ça plane !. Documentation actualisée le 2 décembre 2026 ; le bilan de livraison figure dans les [notes de version](RELEASE_v0.5.11.md).

## Une nature présente par petites touches

La vallée propose des rencontres occasionnelles avec des chevreuils, des chamois, des canards près du lac et des oiseaux en vol plané. Leur présence et leur emplacement varient dans les habitats adaptés : les animaux ne restent pas à des points fixes et ne disposent pas de repères sur la carte. Des bouquets de fleurs, des touffes de fétuque, quelques jeunes pins et une petite roselière complètent le paysage.

Le dosage reste volontairement léger : petits groupes espacés, rencontres peu nombreuses et cinq secteurs fleuris. Les zones de préparation, les départs, l’aérodrome et les installations de la télécabine gardent leur dégagement. La végétation fine apparaît à proximité pour préserver la fluidité.

## Une marche plus naturelle

- **ZQSD**, **WASD** ou les **flèches** : avancer, reculer et se déplacer sur le côté.
- **Souris** : regarder autour de soi à pied.
- **Maj + avancer** : courir au sol.
- **Réglages → Caméra à pied** : choisir **Fixe**, **Discrète** ou **Naturelle**. Le choix est conservé.

Les départs et les arrêts sont progressifs. La marche atteint **3,6 m/s** et la course **7,8 m/s**, soit une hausse de **20 %** par rapport au premier réglage. Le balancement latéral et le léger roulis de caméra sont un peu plus marqués ; le mouvement vertical reste discret. Les sons de pas suivent la distance réellement parcourue. Le suivi du planeur en vol conserve une vue stable et un déplacement à **2,4 m/s**. **Fixe** enlève le balancement de marche pour ceux qui le préfèrent.

## Une carte couleur du décor actuel

Ouvrir **Carte** depuis le menu, ou appuyer sur **F2** en jeu. La carte occupe tout l’écran, avec une barre de commandes en bas partagée avec l’éditeur de parcours. La vue du dessus est calculée à partir du décor de la session : relief, arbres, lac, bâtiments et installations. Elle se recalcule après déplacement ou zoom, puis régulièrement tant qu’elle est ouverte.

| Action | Commande |
| --- | --- |
| Zoomer autour du pointeur | Molette |
| Déplacer la carte | Glisser le fond avec le bouton gauche ou droit |
| Zoomer depuis les boutons | **Zoom − / Zoom +** |
| Revenir sur sa position | **Ma position** |
| Recalculer l’image immédiatement | **Actualiser** |
| Fermer la carte | **F2** ou **Échap** |
| Revenir de l’éditeur à la carte | **Retour carte** ou **Échap** |

Le nord est en haut : **X augmente vers le nord, Y vers l’est**. Les coordonnées et les distances sont en mètres. Les repères de sites et le matériel de lancement se superposent au décor ; les détails visibles dépendent du zoom. Les rencontres avec la faune se découvrent en explorant, sans boutons de localisation des animaux.

## Créer puis voler un défi

1. Dans **Carte**, ouvrir l’éditeur de parcours depuis la barre du bas. Les réglages apparaissent dans un panneau flottant à droite, au-dessus de la carte plein écran.
2. Donner un nom au parcours. Avec **Ajouter**, cliquer sur la carte pour poser le départ, les balises intermédiaires et l’arrivée : de **2 à 32 zones** au total.
3. Cliquer sur une zone pour la sélectionner, puis glisser son centre pour la déplacer. **Sélectionner** évite d’ajouter une zone par erreur. **↑ Avant**, **↓ Après** et **Retirer** permettent de revoir l’ordre ; **Annuler le geste** revient sur la dernière modification.
4. Régler le **rayon**, de **5 à 1 000 m**, par pas de 1 m, et le **plafond**, de **5 à 3 000 m** au-dessus du sol au centre de la zone. **0 signifie sans plafond**. Les cercles consécutifs doivent être séparés.
5. Choisir **Enregistrer**, ou **Préparer la course** pour enregistrer et préparer le défi.

**Retour carte** ou **Échap** quitte l’éditeur et retrouve la carte. Si des modifications ne sont pas enregistrées, une confirmation protège le brouillon.

**Réduire** masque les réglages pour examiner tout le parcours. **Modifier le parcours** les réaffiche. Le retour à la carte conserve le zoom et la position affichée.

Dans **Affichage du parcours**, **Afficher les zones en vol** permet de rendre les repères visibles ou de les masquer. **Cylindres transparents** ajoute une surface translucide aux contours. Huit couleurs sont proposées : cyan, or, orange, rouge, violet, bleu, vert et blanc. Ces choix sont enregistrés avec chaque course et appliqués lorsqu’on la prépare. Ils restent mémorisés quand l’affichage est désactivé ; les zones restent toujours modifiables sur la carte.

Deux réglages d’**opacité**, de **0 à 100 %**, distinguent **la zone à franchir** des **autres zones à venir**. Ils sont conservés avec la course. À **0 %**, la catégorie concernée est entièrement masquée en vol, y compris ses contours et son étiquette. Les zones déjà franchies disparaissent ; le réglage actif s’applique automatiquement à la prochaine zone. Ces choix d’affichage ne modifient pas la validation des passages ni le chronomètre.

Les cylindres translucides laissent voir le paysage, respectent les obstacles et ne créent aucune collision. Une zone sans plafond se termine par un fondu visuel en hauteur, sans limite supérieure pour valider le passage.

Rejoindre le premier cercle en vol. Le départ se déclenche lorsque le planeur **en sort latéralement**, dans sa plage de hauteur autorisée. Entrer ensuite dans chaque balise, puis dans l’arrivée, **dans l’ordre**. Chaque zone forme un cylindre vertical au-dessus du sol à son centre. Un passage au-dessus du plafond ne valide pas la zone. L’affichage en vol indique le chronomètre, la prochaine zone, sa distance et le record personnel.

Les parcours et leurs meilleurs temps sont conservés localement. Modifier les positions, rayons ou plafonds remet le record de ce parcours à zéro ; changer seulement son nom, sa couleur ou son affichage le conserve. La bibliothèque accueille jusqu’à **64 parcours**. **Arrêter le défi** termine la tentative active. Une interruption du vol, un contact avant l’arrivée ou le passage en vue libre invalide la tentative.

Pour sauvegarder manuellement la bibliothèque, conserver le fichier **`Saved/Courses/Challenges.json`** du simulateur. La suppression d’un parcours demande confirmation et enlève aussi son record.

## Aperçus de développement du 26 novembre 2026

Ces captures proviennent des essais dans Unreal Editor ; elles ne représentent pas une validation de l’installeur final.

- [Carte couleur plein écran](design/exploration/map-fullscreen.png)
- [Éditeur avec panneau flottant](design/exploration/course-fullscreen.png)
- [Parcours avec panneau réduit](design/exploration/course-fullscreen-collapsed.png)
- [Couleur, affichage et deux opacités](design/exploration/course-display-settings.png)
- [Cylindres transparents en jeu](design/exploration/course-transparent-cylinders.png)
- [Même parcours avec opacité à zéro](design/exploration/course-zero-opacity.png)
- [Affichage du défi en vol](design/exploration/exploration-course-hud.png)
- Captures du premier état du décor : [chevreuils](design/exploration/exploration-roe-deer.png), [chamois](design/exploration/exploration-chamois.png), [canards](design/exploration/exploration-shore.png) et [petits massifs fleuris](design/exploration/exploration-wildflowers.png). Les animaux photographiés ne signalent plus des emplacements permanents.

## Validation du 26 novembre 2026

Compilation de la cible de développement Editor réussie. Les six tests ciblés des parcours, de la locomotion et des rencontres animales passent. Le test en jeu vérifie l’image de carte, le déplacement et l’annulation d’une balise, l’enregistrement puis le rechargement dans l’éditeur, la protection du brouillon, le chronomètre suspendu dans les menus, les passages dans l’ordre, la sauvegarde du record et l’invalidation après récupération ou vue libre. Le test du pilote passe également les obstacles et les escaliers dans les deux sens avec les nouvelles vitesses.

Le rendu plein écran a été vérifié à **1 600 × 1 000 pixels**, avec captures de la carte, du panneau de sites et de l’éditeur ouvert puis réduit. Le retour de l’éditeur conserve la position et le zoom. La preuve de faune vérifie le délai initial sans rencontre, le placement variable, la pause dans les menus, le maintien des animaux regardés et l’absence de collision des animaux masqués.

Après l’ajout des cylindres et des opacités, les **cinq tests des parcours** passent, y compris la traversée rapide de zones de **5 m**, la compatibilité des anciens fichiers et la sauvegarde des options d’affichage. La preuve en jeu vérifie les réglages de **32 % / 9 %**, l’annulation, le rechargement, les couleurs, les cylindres avec ou sans plafond, le masquage à **0 %**, les menus et l’arrêt du défi. Après franchissement, la prochaine zone reçoit bien l’opacité active. Les captures correspondantes ont été contrôlées visuellement.

Ces essais du 26 novembre 2026 ont été réalisés avec des profils isolés sous `work/`, sans modifier les réglages ni les parcours du joueur. Ils précèdent la préparation de la livraison 0.5.11.
