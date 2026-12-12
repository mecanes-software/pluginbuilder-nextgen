# Contribuer

Merci d'envisager une contribution. Ce projet est une application de bureau Qt 6
open source ; la clarté et la maintenabilité comptent autant que les
fonctionnalités.

## 1. Avant de commencer

- Lire [Architecture](architecture.md) et [Backend](backend.md).
- Consulter les tests existants et la page [Build & tests](build-and-test.md).
- Pour un changement important, ouvrir d'abord une issue pour discuter de la
  conception.

## 2. Flux de travail

1. Forker le dépôt et créer une branche ciblée.
2. Faire le plus petit changement cohérent.
3. Ajouter ou mettre à jour les tests.
4. Mettre à jour la documentation dans **`docs/en` et `docs/fr`**.
5. Lancer le build complet et la suite de tests.
6. Ouvrir une pull request avec une description claire et des captures pour les
   changements d'interface.

Ne pas committer les dossiers de build, les artefacts QDS générés, les fichiers
`.qtds` ni l'état des IDE. Voir le `.gitignore` du dépôt.

## 3. Style C++

- C++17, conventions Qt 6.
- Préférer `QString`, `QDir`, `QFileInfo`, `QSaveFile` à `std::filesystem` pour
  rester cohérent avec le reste du code.
- Garder le thread de l'interface libre de tout travail bloquant. Le travail long
  appartient à `QProcess` ; ne pas ajouter de threads de travail sans raison
  mesurée.
- Utiliser `Q_OBJECT`, `Q_PROPERTY` et les signaux pour les classes exposées au
  QML.
- Valider les données aux frontières (files, réglages, fichiers) et échouer avec
  un message clair.
- Ne pas utiliser `system()`. Passer des listes d'arguments à `QProcess`.
- Préserver le motif de persistance atomique (`QSaveFile` + `cancelWriting()` en
  cas d'écriture partielle).
- Garder `PbCore` libre de Qt Quick, Widgets et QML. C'est ce qui le rend
  testable sans interface graphique.

### Commentaires bilingues

Chaque classe, structure, enum, fonction, signal, slot, propriété et variable
membre doit avoir un commentaire bilingue. Les blocs uniquement français ou
uniquement anglais ne sont pas acceptés.

Exemple d'en-tête :

```cpp
/**
 * @brief EN: Validates a build task before starting UAT.
 *        FR: Valide une tâche de build avant de lancer UAT.
 *
 * @param task  EN: Task to validate. / FR: Tâche à valider.
 * @param error EN: Optional error message. / FR: Message d'erreur optionnel.
 * @return EN: true when the task is safe to run. / FR: true si la tâche peut être lancée.
 */
static bool validateTask(const BuildTask &task, QString *error = nullptr);
```

Exemple de membre :

```cpp
QQueue<BuildTask> m_queue; ///< EN: Pending tasks. / FR: Tâches en attente.
```

Exemple d'implémentation :

```cpp
// EN: A crash emits errorOccurred() then finished(); only FailedToStart
//     must conclude here, otherwise the task would be finished twice.
// FR: Un crash émet errorOccurred() puis finished() ; seul FailedToStart
//     doit conclure ici, sinon la tâche serait terminée deux fois.
```

Garder les déclarations `Q_PROPERTY` sur une ligne avec un espacement compact :

```cpp
Q_PROPERTY(QString version READ version WRITE setVersion NOTIFY versionChanged)
```

## 4. Style QML

- Utiliser la palette sombre partagée ; éviter les couleurs littérales quand une
  propriété de palette existe.
- Préférer `Layout.fillWidth`, `Layout.preferredHeight` dans les éléments gérés
  par un layout.
- Les fichiers `.ui.qml` ne doivent pas contenir de JavaScript impératif hors
  `Connections`.
- Ajouter `Accessible.role` / `Accessible.name` aux contrôles interactifs
  personnalisés.
- Garder `MainScreenForm.ui.qml` visuel ; mettre le comportement dans
  `MainScreen.qml`.
- Ajouter les nouveaux fichiers QML à
  `PluginBuilderNextGenContent/CMakeLists.txt`.
- Les commentaires doivent expliquer les sections, propriétés et bindings non
  évidents, en anglais et en français.

## 5. Tests

- Ajouter un test Qt pour chaque changement de comportement backend.
- Lier `PbCore` directement pour les tests de logique ; utiliser
  `FakeTaskRunner` pour les tests d'ordonnancement au lieu de lancer un vrai UAT.
- Utiliser `QTemporaryDir` et des chemins de test ; ne jamais toucher aux vraies
  données utilisateur.
- Utiliser `QSignalSpy` pour les flux asynchrones `QProcess`/packaging.
- Une correction de bug doit inclure un test de régression qui échoue avant la
  correction.
- Lancer :

```powershell
cmake --build .\PluginBuilderNextGenApp-Debug --target all --parallel
ctest --test-dir .\PluginBuilderNextGenApp-Debug --output-on-failure
```

## 6. Documentation

Tout changement visible par l'utilisateur ou architectural doit mettre à jour :

- `README.md` pour la vue d'ensemble ;
- `docs/en/*` et `docs/fr/*` pour les détails ;
- les blocs de commentaires des fichiers concernés.

Les pages française et anglaise doivent rester synchronisées. Si vous n'êtes pas
à l'aise dans une langue, dites-le dans la PR et un mainteneur pourra aider.

## 7. Règles d'architecture

- QML ne doit pas créer d'objets `QProcess` ni parser de fichier de file.
  Utiliser `BuildQueue`.
- `BuildQueue` est le seul propriétaire de la comptabilité job/tâche et le seul
  objet que QML appelle pour les actions de file.
- `TaskScheduler` possède la concurrence, la priorité, les nouveaux essais et
  l'annulation.
- `ProcessTaskRunner` possède un processus et un pipeline de packaging.
- `UatCommandBuilder` est le seul endroit qui construit les arguments UAT.
- `JobExecution` est le seul endroit qui dérive un statut de job depuis ses
  tâches.
- `JobStorage` est le seul écrivain de `jobs.json`.
- `SettingsManager` est le seul propriétaire de `QSettings` et du registre
  Engine.
- `JobLogWriter` est le seul écrivain des journaux par job.
- `PostBuildPipeline` est le seul endroit qui supprime des sous-dossiers du
  package ou archive un package.
- Les nouveaux statuts doivent être ajoutés à `pb::JobStatus` /
  `pb::TaskStatus` et traités par `JobExecution` et `BuildQueue`.

## 8. Checklist sécurité

Avant de soumettre :

- [ ] Les nouvelles valeurs de ligne de commande sont validées.
- [ ] Un JSON importé ne peut pas effacer la file en cas d'erreur de parsing.
- [ ] Les écritures de fichiers utilisent `QSaveFile` quand approprié.
- [ ] Les chemins d'erreur émettent un message/log visible.
- [ ] Une archive ratée ne supprime pas un build réussi.
- [ ] Aucun secret ni chemin personnel n'est commité.
- [ ] Les logs/docs ne contiennent pas de vraies données utilisateur.

## 9. Messages de commit

Utiliser un sujet impératif court et un corps expliquant le pourquoi et
l'impact :

```text
fix(queue): keep multi-target jobs building until the last task

A job was marked done after the first task because taskFinished was
handled per task. Track the aggregate in JobExecution and only finalize
when every task has finished, so a two-version job no longer reports
success while the second version is still compiling.
```

## 10. Checklist de relecture

- Le changement préserve-t-il l'invariante d'un seul résultat terminal par
  tâche ?
- Préserve-t-il une seule version à la fois par plugin ?
- La file reste-t-elle atomique et récupérable ?
- L'interface reste-t-elle utilisable avec zéro/un/plusieurs engines et jobs ?
- Les tests couvrent-ils les chemins d'échec, d'annulation et de nouvel essai ?
- Les docs EN/FR et les commentaires sont-ils à jour ?

## 11. Licence

En contribuant, vous acceptez que votre contribution soit sous licence MIT (voir
`LICENSE`).
