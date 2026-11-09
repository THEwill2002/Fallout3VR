# Bugs connus — dernière version RC25, 9 novembre 2026

Le développement est terminé. La version reste disponible avec ses sources sous licence MIT pour les curieux et les personnes souhaitant la reprendre. William a depuis confirmé que l’UHD fonctionne. Les autres défauts ci-dessous ne sont pas tous résolus; un test automatisé ne remplace pas une confirmation en jeu.

| Problème | État et travail effectué |
|---|---|
| PNJ invisibles à l'extérieur | Visibilité confirmée rétablie par William en RC21. Cette correction est conservée. |
| PNJ qui glissent / animations figées | Premier F8 analysé : certains os varient très peu malgré le déplacement. Suivi de la caméra native ajouté pour rapprocher le point de vue utilisé par le moteur de celui du casque. Cause et résultat complet encore à confirmer. |
| Eau avec sections absentes et rebords clignotants | William constate une amélioration en RC22, mais des disparitions persistent surtout lors des rotations rapides. RC23 réactive la marge de visibilité avec le suivi des mains. Tests réussis; résultat au casque non confirmé. Reflets simplifiés; cheats non démontrés comme cause. |
| Lumières intérieures qui disparaissent selon l'angle | Moins marquées selon William, mais présentes lors de rotations rapides. Les six plans de découpe restent corrigés; RC23 ajoute la marge de visibilité native. À confirmer au casque. |
| Buissons flottants en baissant la tête | Nouveau F8 RC23 : variante de végétation animée non reconnue (`16690822`). RC24 suit les copies intermédiaires des positions pour appliquer la correction VR. Régression réelle réussie; confirmation au casque restante. Les autres disparitions de gazon restent distinctes. |
| Laser parallèle mais décalé du canon | William confirme le laser correct en RC23. Même origine suivie et suivi du rayon conservés; direction désormais prise directement sur l'axe suivi. Retester pour éviter une régression. |
| Pistolet décalé / autres armes | William constate que le pistolet reste décalé et que les autres armes testées semblent correctes. Cinq captures montrent un canon affiché incliné d’environ 8° par rapport au rayon suivi. RC25 aligne cet assemblage autour de la poignée; rayon et autres profils conservés. Tests géométriques réussis, impacts en jeu à confirmer. |
| Fast travel impossible sur la carte | Correction RC21 conservée : joystick droit pour le pointeur, gâchette droite pour cliquer le marqueur, A pour confirmer. Restrictions normales du jeu conservées. Pas encore de confirmation en jeu. |
| Marche interrompue / direction fausse en entrant dans l'eau | Reprise après une courte perte d'entrée et déplacement fondé sur le cap du personnage conservés, tests réussis. Validation de Trever restante. |
| Main droite sans arme de Trever, corps attaché | Les suppressions exactes des pièces capturées sont conservées et limitées à la première personne. Aucun F8 sans arme dans ce lot : son orientation ne peut pas être calibrée avec certitude. Pas de nouvelle rotation arbitraire. |
| Texture du boîtier du Pip-Boy | F8 confirmé : calibration modifiée entre les passes de profondeur et d’éclairage. RC25 utilise une seule calibration par image; test réel échouant en RC24 et passant en RC25. Rendu final au casque à confirmer. |
| Tir ou marche qui ne s’arrêtent plus | RC25 ajoute un relâchement indépendant du rendu, des répétitions si le relâchement échoue et un retour au neutre avant reprise. Scénarios de perte d’entrée, de focus et de rendu bloqué testés sans envoyer de commandes réelles. Disparition du symptôme en jeu à confirmer. |
| Bras ou Pip-Boy selon la tenue | Variantes toujours possibles. Étude de la classification par os dans FNVVR : piste plus générale que les empreintes de tenue, mais les liens squelette/maillage de Fallout 3 restent à vérifier. Système actuel conservé; pas de corps IK ajouté. |
| Fusil laser à deux mains | Déjà confirmé fonctionnel par William; conservé. |
| Minigun à deux mains | Profil ajouté en RC21; tests de sélection réussis, prise en jeu à confirmer. |
| Swing de mêlée | Détecteur et garde-fous testés. Le profil reconnu reste le bâton de police; pas de collisions physiques universelles pour toutes les armes. |
| Audio qui ne suit pas la vue | Le suivi de caméra native constitue une tentative de correction; pas de validation au casque ni de nouveau moteur audio. |
| Saccades mains/HUD | Publication des poses avancée avant les attentes GPU. Le rendu alterné demeure; pas de stéréo simultanée ajoutée, ni de gain chiffré annoncé. |
| UHD | William a confirmé son fonctionnement après les essais RC25. Transport 2160 × 2160 par œil depuis une source 2880 × 2160. HD reste le profil par défaut; performances et stabilité sur tous les PC non garanties. |
| Lancement / portabilité | Détection, récupération et prévalidation conservées. RC25 protège les journaux par session et relève la mémoire du jeu sans interrompre la partie si ce relevé échoue. Prévalidation et tests sur dossiers factices ne garantissent pas l’absence de plantage en jeu. |

Le HUD au poignet et un corps IK complet ne sont pas implémentés. Aucune nouvelle version officielle n’est prévue. Ctrl+U masque/réaffiche le HUD de jeu.
