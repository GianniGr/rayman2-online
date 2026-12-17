# Co-op cutscene presentation checks

Record each camera change, the last frame and the first frame back in gameplay from both seats. A scene can intentionally show no hero.

| Case | Expected presentation |
|---|---|
| Both alive | The original scene controls the visible cast. Extra co-op avatars and overhead labels disappear. |
| One dead | The same cast appears on both clients regardless of which seat died. No overhead labels or respawn banner obstruct the scene. |
| Return to gameplay | Restore ordinary rendering and the connected teammate's label and health bar. Keep the local nameplate hidden. |
| Pause, freeze or boss gameplay | A routine pause or camera change alone must not trigger cinematic hiding. |

Verify that rendering does not modify either player's health, spawn, input ownership, checkpoint data or score. Test entering a new map while a scene is active to check for stale visibility.
