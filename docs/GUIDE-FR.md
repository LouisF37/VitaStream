# Le guide de VitaStream

VitaStream affiche sur la PS Vita les jeux d'un PC équipé de [Sunshine](https://app.lizardbyte.dev/Sunshine) et ceux d'une PS5
ou d'une PS4, à la maison ou par Internet. Ce guide décrit la version **0.1.0-beta.1**. La version installée s'affiche en bas à
gauche quand le menu est sélectionné, et dans *Aide > À propos*.

In English: [GUIDE.md](GUIDE.md) · Le parcours, version par version : [HISTORIQUE.md](HISTORIQUE.md)

- [Installer](#installer) · [Ajouter un PC](#ajouter-un-pc) · [Ajouter une PS5](#ajouter-une-ps5) · [Les boutons](#les-boutons)
- [Les six sections](#les-six-sections) · [Pendant le jeu](#pendant-le-jeu) · [Réglages](#réglages)
- [Jouer à distance](#jouer-à-distance) · [Quand ça ne va pas](#quand-ça-ne-va-pas)

## Installer

Copiez `vitastream-v<version>.vpk` sur la Vita et installez-le avec VitaShell. VitaStream a sa propre bulle et son propre
dossier (`ux0:data/vitastream`) : elle s'installe à côté de VitaMoon et de VitaPlay sans y toucher.

**Au premier lancement**, elle copie ce qu'elle trouve : les PC, les jeux, les réglages et les sessions de VitaMoon ; les consoles,
les réglages, les dispositions de touches, la connexion à PlayStation et les sessions de VitaPlay (ou de VitaRPS5). Rien n'est à
réappairer. La copie se fait une seule fois : ce que vous changez ensuite dans une appli ne change pas dans l'autre.

**Ne donnez à personne le dossier `ux0:data/vitastream` en entier** : il contient les clés avec lesquelles la Vita se connecte
à vos PC et à vos consoles. Le rapport d'une session et les journaux de la PS5 ne les contiennent pas.

## Ajouter un PC

Installez Sunshine sur le PC et laissez-le tourner. Sur la Vita, *PC > Ajouter un PC* : VitaStream trouve le PC, affiche un code à
saisir dans la page de Sunshine (`https://<adresse du PC>:47990`, onglet *PIN*), puis teste la connexion. Les jeux affichés sont
ceux que Sunshine publie : page de Sunshine, *Applications*, *Add New*.

## Ajouter une PS5

1. **Sur la console** : *Paramètres > Système > Lecture à distance*, activez-la. Pour pouvoir la réveiller : *Système > Économie
   d'énergie > Fonctionnalités disponibles en mode repos*, *Rester connecté à Internet* et l'allumage depuis le réseau.
2. **Sur la Vita** : *PS5 > Ajouter une PS5*. Choisissez la console, ou saisissez son adresse.
3. **Le code** : sur la console, *Lecture à distance > Associer le périphérique*. Saisissez ses huit chiffres.

La console veut savoir quel compte s'appaire : la Vita doit être connectée au même compte PlayStation, dans ses propres
paramètres. Sinon, son numéro se saisit dans *Réglages > PS5 > Compte et réseau*. Une PS4 s'ajoute de la même façon.

## Les boutons

| Bouton | Effet |
|---|---|
| Flèches | se déplacer |
| ✕ | ouvrir, choisir |
| ○ | revenir ; depuis une section, aller au menu |
| △ | les options de ce qui est sélectionné |
| L, R | changer d'onglet (Réglages) |

Tout se fait aussi au doigt : un premier appui sélectionne, un second ouvre.

## Les six sections

**Jeux.** La grande carte reprend le dernier jeu du PC ; à côté, la dernière PS5 jouée, à une touche. Dessous, tous les jeux
du PC.

![Les jeux](screenshots/fr/games.png)

**PC.** Vos PC et leur état. △ : réveiller, tester la connexion, *Maison* ou *À distance*, changer l'adresse, renommer, oublier.

**PS5.** Vos consoles : *Allumée*, *Mode repos*, *À distance* ou *Absente*. ✕ s'y connecte, et la réveille au besoin. △ : choisir le
chemin (réseau de la maison, lien direct, PlayStation), l'adresse de votre box, renommer, appairer à nouveau, oublier.

![Les consoles](screenshots/fr/ps5.png)

**Sessions.** Les parties du PC et de la PS5 dans la même liste, avec la même note, les chiffres et un conseil. △ sur une
partie du PC : son rapport sur un téléphone. △ sur une partie PS5 : les journaux sur un téléphone.

![Les sessions](screenshots/fr/sessions.png)

**Réglages** et **Aide** : voir plus bas.

Un seul moteur tourne à la fois. Lancer une PS5 pendant qu'un jeu du PC est en pause arrête son flux, après une question ; le
jeu reste ouvert sur le PC.

## Pendant le jeu

| Geste | Jeu du PC | PS5 |
|---|---|---|
| Le menu en jeu | **L + R + SELECT**, ou trois doigts sur l'écran | **L + R + START**, ou trois doigts sur l'écran |
| Pause | **START + L + R** | |
| Clavier | **START + gauche** | s'ouvre quand la PS5 attend un texte (option en test) |
| Couper le micro | | maintenir **L + R + SELECT**, ou toucher son icône |

Le menu de la PS5 : reprendre, la touche PS, le pavé tactile, l'affichage, les statistiques, *Pleine qualité* (relance la connexion
quand la PS5 a baissé son débit), les tests, quitter la partie (deux appuis).

## Réglages

| Onglet | Ce qu'on y trouve |
|---|---|
| **Général** | langue, statistiques à l'écran, alerte de connexion, valider avec rond : pour les deux |
| **PC** | connexion, reconnexion, affichage, résolution, images par seconde, débit, continuer après une perte, remplir l'écran |
| **Touches PC** | manette annoncée au PC, écran tactile, pavé arrière, coins, capteurs de mouvement, clavier |
| **PS5** | profil, résolution, débits, affichage, connexion au lancement ; puis *Touches et micro*, *Compte et réseau*, *Quand le Wi-Fi faiblit*, *Options en test* |
| **Apparence** | sept thèmes, couleur, taille du texte, ciel, transitions, sons |
| **Avancé** | ce qu'il ne faut toucher que pour une raison précise, pour le PC |

![Les réglages](screenshots/fr/settings.png)

**Les thèmes** : les cinq ciels de VitaMoon, *Trait de lumière* (VitaPlay) et *Vagues* (VitaRPS5). Ces deux-là existent en Océan,
Braise, Orchidée, Mousse et Graphite.

![Le thème Vagues](screenshots/fr/waves.png)

## Jouer à distance

**Le PC.** Ouvrez sur la box, vers le PC, les ports de Sunshine : TCP 47984, 47989, 48010 et UDP 47998 à 48000. Jamais 47990, qui est
sa page de réglages. Jouez une fois à la maison : l'adresse de la box est retenue. Le PC ne se réveille pas depuis Internet.

**La PS5, par PlayStation.** *PS5 > Compte PlayStation* : vous vous connectez une fois, sur un téléphone, et le mot de passe ne passe
jamais par la Vita. Rien à ouvrir sur la box.

**La PS5, par le lien direct.** Souvent plus rapide. Ouvrez sur la box, vers la console : TCP 9295 et UDP 9296, 9297, 9302, 9303.
VitaStream essaie ce chemin d'abord.

## Quand ça ne va pas

| Ce que vous voyez | À essayer |
|---|---|
| Des saccades ou des arrêts | la session dit quoi essayer. Sur la Vita, coupez l'économie d'énergie Wi-Fi et le Bluetooth ; rapprochez-vous de la box |
| La PS5 est *Absente* | est-elle allumée ou en mode repos, sur le même réseau ? sinon, *Ajouter une PS5 > Saisir son adresse* |
| « déjà utilisée à distance » | attendez une minute : la console n'a pas encore lâché la dernière session |
| Le PC n'apparaît pas | Sunshine tourne-t-il ? même réseau ? sinon, saisissez son adresse |

**Pour signaler un problème.** Jeu du PC : *Sessions*, △, *Rapport sur un téléphone*. PS5 : *Sessions*, △, *Journaux sur un téléphone*.
Le téléphone, sur le même Wi-Fi, lit le code et télécharge un fichier sans adresse ni mot de passe. Ils sont aussi dans
`ux0:data/vitastream/logs`, `stats` et `ps5/logs`.
