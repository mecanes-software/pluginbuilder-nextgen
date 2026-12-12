# Contribuer

Merci d'envisager une contribution. Ce projet est une application desktop Qt 6
open source ; la clarté et la maintenabilité comptent autant que les
fonctionnalités.

## 1. Avant de commencer

- Lire [Architecture](architecture.md) et [Backend](backend.md).
- Consulter les tests existants et la page [Build & tests](build-and-test.md).
- Pour un changement important, ouvrir une issue pour discuter du design.

## 2. Workflow

1. Forker le dépôt et créer une branche ciblée.
2. Faire le changement le plus petit et cohérent possible.
3. Ajouter ou mettre à jour les tests.
4. Mettre à jour la documentation dans **`docs/en` et `docs/fr`**.
5. Lancer le build complet et la suite de tests.
6. Ouvrir une pull request claire, avec captures pour les changements UI.

Ne pas committer les dossiers de build, les artefacts QDS générés, les fichiers
`.qtds` ou l'état IDE. Voir le `.gitignore` du dépôt.

## 3. Style C++

- C++17, conventions Qt 6.
- Préférer `QString`, `QDir`, `QFileInfo`, `QSaveFile` à `std::filesystem` pour
  rester cohérent avec le reste du code.
- Garder le thread UI libre : le travail long appartient à `QProcess` ou à un
  worker explicitement conçu.
- Utiliser `Q_OBJECT`, `Q_PROPERTY` et les signaux pour les classes exposées au
  QML.
- Valider les données à la frontière (files, réglages, fichiers) et échouer avec
  un message clair.
- Ne jamais utiliser `system()`. Passer des listes d'arguments à `QProcess`.
- Préserver le schéma de persistance atomique (`QSaveFile`, `.bak`, quarantaine).

### Commentaires bilingues

Chaque classe, struct, enum, fonction, signal, slot, propriété et variable membre
doit avoir un commentaire bilingue.

Exemple d'en-tête :

```cpp
/**
 * @brief EN: Validates a build task before starting UBT.
 *        FR: Valide une tâche de build avant de lancer UBT.
 *
 * @param task  EN: Task to validate. / FR: Tâche à valider.
 * @param error EN: Optional error message. / FR: Message d'erreur optionnel.
 * @return EN: true when the task is safe to run. / FR: true si la tâche peut être lancée.
 */
static bool validateTask(const BuildTask &task, QString *error = nullptr);
```

Membre :

```cpp
QQueue<BuildTask> m_queue; ///< EN: Pending tasks. / FR: Tâches en attente.
```

Implémentation :

```cpp
// EN: A crash emits errorOccurred() then finished(); only FailedToStart
//     must conclude here, otherwise the task would be finished twice.
// FR: Un crash émet errorOccurred() puis finished() ; seul FailedToStart
//     doit conclure ici, sinon la tâche serait terminée deux fois.
```

## 4. Style QML

- Utiliser la palette sombre partagée ; éviter les couleurs littérales quand une
  propriété de palette existe.
- Préférer `Layout.fillWidth`, `Layout.preferredHeight` dans les items gérés par
  un layout.
- Les fichiers `.ui.qml` ne doivent pas contenir de JavaScript impératif hors
  `Connections`.
- Ajouter `Accessible.role` / `Accessible.name` aux contrôles interactifs custom.
- Garder `MainScreenForm.ui.qml` visuel ; le comportement va dans
  `MainScreen.qml`.
- Ajouter les nouveaux fichiers QML à
  `PluginBuilderNextGenContent/CMakeLists.txt`.
- Les commentaires expliquent les sections, propriétés et bindings non évidents.

## 5. Tests

- Ajouter un Qt Test pour chaque changement de comportement backend.
- Utiliser `QTemporaryDir` et les chemins en mode test ; ne jamais toucher aux
  données réelles.
- Utiliser `QSignalSpy` pour les flux asynchrones `QProcess`/ZIP.
- Un correctif de bug doit inclure un test de régression qui échoue avant.
- Lancer :

```powershell
cmake --build .\PluginBuilderNextGenApp-Debug --target all --parallel
ctest --test-dir .\PluginBuilderNextGenApp-Debug --output-on-failure
```

## 6. Documentation

Tout changement visible ou architectural doit mettre à jour :

- `README.md` pour la vue d'ensemble ;
- `docs/en/*` et `docs/fr/*` pour les détails ;
- les blocs de commentaires des fichiers source concernés.

Les pages française et anglaise doivent rester synchronisées. Si vous n'êtes pas
à l'aise dans une langue, signalez-le dans la PR ; un mainteneur aidera.

## 7. Règles d'architecture

- Le QML ne crée pas de `QProcess` et ne parse pas la file lui-même. Utiliser
  `BuildQueue`.
- `BuildQueue` est le seul propriétaire du comptage job/tâche.
- `BuildRunner` possède le cycle des processus et la conclusion unique d'une
  tâche.
- `JobStorage` est le seul écrivain de `jobs.json`.
- `SettingsManager` est le seul propriétaire de QSettings et de la détection UE.
- `ZipHelper` possède la sélection d'outil ZIP et la vérification des archives.
- Tout nouveau statut doit être ajouté à `JobStatus` et géré par `BuildQueue`.

## 8. Checklist sécurité

Avant de soumettre :

- [ ] Les nouvelles valeurs de ligne de commande sont validées.
- [ ] Le JSON importé est borné et validé.
- [ ] Les écritures fichier utilisent `QSaveFile` quand approprié.
- [ ] Les chemins d'erreur émettent un message/log visible.
- [ ] Aucun secret ni chemin personnel n'est commité.
- [ ] Les logs/docs ne contiennent pas de données utilisateur réelles.

## 9. Messages de commit

Utiliser un sujet court à l'impératif et un corps expliquant le pourquoi :

```text
fix(queue): keep multi-target jobs building until the last task

A job was marked done after the first task because taskFinished was
handled per task. Track remaining tasks per job and only finalize when
the counter reaches zero.
```

## 10. Checklist de relecture

- Le changement préserve-t-il l'invariant « un seul signal terminal » ?
- La file reste-t-elle atomique et récupérable ?
- L'UI reste-t-elle utilisable avec zéro/un/plusieurs moteurs et jobs ?
- Les nouvelles valeurs sont-elles sûres pour un `.bat` via `cmd.exe` ?
- Les tests couvrent-ils les échecs et l'annulation ?
- Les docs/commentaires EN/FR sont-ils à jour ?

## 11. Licence

En contribuant, vous acceptez que votre contribution soit sous licence MIT (voir
`LICENSE`).
