# Versions et mises à jour de Harmonia

## Le numéro de version : `MAJEUR.MINEUR.PATCH`

Exemple : `1.4.7`.

| Partie   | Quand elle change                                        | Qui la change                   |
|----------|----------------------------------------------------------|---------------------------------|
| MAJEUR   | Changement cassant (voir plus bas)                       | **À la main**, dans une PR      |
| MINEUR   | Nouvelles fonctionnalités (une « release » du CHANGELOG) | **À la main**, dans une PR      |
| PATCH    | À chaque déploiement sur `main`                          | **Automatique** (CI)            |

Tout est dans `CMakeLists.txt`, en haut :

```cmake
set(HARMONIA_VERSION_MAJOR 1)
set(HARMONIA_VERSION_MINOR 4)
set(HARMONIA_MIN_SUPPORTED_VERSION "0.0.0")
```

C'est la seule source de la version : le plugin (VST3 / exe), l'installateur et
`latest.json` la lisent tous de là.

### Le PATCH automatique

Au déploiement, le CI compte les merges sur `main` depuis le dernier commit qui a
changé `HARMONIA_VERSION_MAJOR` ou `HARMONIA_VERSION_MINOR`.

```
dev : passe MINOR 4 -> 5 ──┐
main :                     merge (1.5.1) ── merge (1.5.2) ── merge (1.5.3)
```

Changer le MINEUR remet donc le patch à zéro. Un build local reste en `x.y.0` et ne
propose jamais de mise à jour.

## Faire une release

1. Sur `dev`, monter le MINEUR (ou le MAJEUR) dans `CMakeLists.txt`.
2. Écrire la section en haut du `CHANGELOG.md` : `[1.5.0] - Titre`, puis Added / Changed / Fixed.
   Le début de cette section, jusqu'à la première ligne vide, devient les notes affichées
   dans la pop-up du plugin : on y met ce qui parle aux utilisateurs, et les détails
   techniques après une ligne vide.
3. Merger `dev` dans `main`. `build-deploy.yml` fait le reste :
   - compile et lance les tests, avec le patch calculé ;
   - construit les installateurs Windows (Inno Setup, `installer/Harmonia.iss`) : `HarmoniaSetup.exe`, avec la
     bibliothèque de sons (1,4 Go), et `HarmoniaUpdate.exe`, sans, pour les mises à jour ;
   - construit l'installateur macOS `HarmoniaSetup.pkg`, avec les sons (`packaging/make_pkg.sh`) ;
   - les publie dans une release GitHub `v<version>`, et vérifie qu'ils se téléchargent intacts. Le site pointe sur
     `releases/latest/download/…`, donc toujours sur la dernière ;
   - écrit `latest.json`, qui donne leurs adresses, et l'envoie sur le VPS (`/var/www/harmonia-downloads`) en dernier :
     un plugin ne voit la nouvelle version qu'une fois l'installateur en place.

Un simple correctif n'a besoin de rien : le merge sur `main` donne `1.5.2`, `1.5.3`, etc.,
et les plugins le proposent.

## Les changements cassants (MAJEUR et `min_version`)

Un changement est cassant quand une ancienne version du plugin **ne marche plus** :
route du backend supprimée ou renommée, format de réponse changé, format de preset
illisible par les anciennes versions...

Dans ce cas, dans la même PR :

1. monter le MAJEUR (`1.x` -> `2.0`) ;
2. mettre `HARMONIA_MIN_SUPPORTED_VERSION` à la première version qui marche (`"2.0.0"`).

Toute version plus ancienne affiche alors une fenêtre **« Update required »** qu'on ne
peut pas fermer : il ne reste que « Update now ».

Conseil : faire évoluer le backend de façon compatible quand c'est possible (garder
l'ancienne route quelque temps), et ne monter `min_version` que quand l'ancienne
version est vraiment cassée.

## Ce que voit l'utilisateur

```
Démarrage du plugin
   └─ lit https://harmonia-eip.com/downloads/latest.json (en fond, une fois par process)
        ├─ même version / plus ancienne / serveur injoignable -> rien
        ├─ plus récente -> pop-up au milieu de l'écran (une fois par lancement) :
        │                   « A new version is available », mise à jour recommandée,
        │                   notes, [Skip this version] [Later] [Update now]
        │                   + pastille « Update 1.5.2 » sous import / export pour la rouvrir
        └─ ma version < min_version -> fenêtre « Update required » ouverte d'office
Update now
   └─ télécharge HarmoniaSetup.exe, vérifie son SHA-256
        ├─ app standalone : installation silencieuse, l'app se ferme et se relance
        └─ dans un DAW : assistant d'installation, qui propose de fermer le DAW
           (le .vst3 est utilisé tant que le DAW est ouvert)
```

L'installateur demande les droits administrateur (Windows le demande) et installe :

- l'app : `C:\Program Files\Harmonia\Harmonia.exe`
- le VST3 : `C:\Program Files\Common Files\VST3\Harmonia.vst3` (le dossier que les DAW scannent)

« Skip this version » est retenu dans `%APPDATA%\Harmonia\HarmoniaUpdateSkip.txt` :
la pastille revient à la version suivante.

## `latest.json`

```json
{
  "version": "1.5.2",
  "min_version": "0.0.0",
  "notes": "[1.5.0] - ...",
  "published_at": "2026-12-03T10:00:00Z",
  "windows": { "url": "HarmoniaSetup.exe", "sha256": "…64 hex…", "size": 4599959 }
}
```

Le plugin ignore la mise à jour si l'installateur n'est pas en HTTPS ou s'il n'y a pas
d'empreinte SHA-256 valide.

## La bibliothèque de sons

Elle est dans les installateurs : l'utilisateur l'a toujours. Ils la posent dans un dossier commun au plugin et à
l'app, `C:\ProgramData\Harmonia\Samples` ou `/Library/Application Support/Harmonia/Samples`, avec un `VERSION.txt`.

- Pour une mise à jour Windows, le plugin compare ce `VERSION.txt` au champ `sounds` de `latest.json` : même version,
  il télécharge `HarmoniaUpdate.exe` (quelques Mo) ; sinon, ou avant la 2.1, `HarmoniaSetup.exe` (1,4 Go).
- Ils viennent de la pré-version `sounds-<version>` de ce dépôt, épinglée dans `packaging/sounds.json`. C'est le
  paquet complet de Harmonia-AI en FLAC 16 bits, ce que le plugin joue de toute façon : `packaging/make_sounds.py` le
  fabrique et vérifie chaque fichier.
- Pour une nouvelle version : lancer `make_sounds.py`, publier l'archive (`gh release create sounds-<version>
  --prerelease`, pour qu'elle ne devienne pas la « latest » du site), changer `packaging/sounds.json`. Tout le monde
  recevra alors l'installateur complet à la mise à jour suivante.
- Chaque fichier d'une release GitHub doit faire moins de 2 Go.

## Tester en local

Un build local ne vérifie rien, sauf si `HARMONIA_UPDATE_URL` pointe vers un `latest.json` :

```powershell
# 1. installateur de test
& "C:\Program Files (x86)\Inno Setup 6\ISCC.exe" /DAppVersion=9.0.0 /Obuild\installer installer\Harmonia.iss
# 2. latest.json à côté (sha256 : (Get-FileHash build\installer\HarmoniaSetup.exe).Hash.ToLower())
# 3. servir le dossier
python -m http.server 8765 --directory build\installer
# 4. lancer l'app avec la variable
$env:HARMONIA_UPDATE_URL = "http://127.0.0.1:8765/latest.json"; .\build\Harmonia_artefacts\Release\Standalone\Harmonia.exe
```

`http://` n'est accepté que pour `localhost` / `127.0.0.1`.

## Limites connues

- **Mises à jour automatiques : Windows seulement.** Sur macOS, il faut retélécharger l'installateur
  (`latest.json` contient déjà sa version et son empreinte, le plugin ne les lit pas encore).
- **Pas de signature de code** : Windows SmartScreen peut avertir au lancement de
  l'installateur. Un certificat de signature de code supprimerait l'avertissement.
- **Pas de signature Apple** : macOS bloque l'installateur la première fois (Réglages Système >
  Confidentialité et sécurité > Ouvrir quand même). Il faudrait un compte Apple Developer (payant) :
  `make_pkg.sh` sait déjà signer avec `HARMONIA_SIGN_APP` et `HARMONIA_SIGN_PKG`.
- Ceux qui ont installé depuis les zips gardent leur ancienne copie là où ils l'ont mise ;
  l'installateur pose la nouvelle aux emplacements standards.
