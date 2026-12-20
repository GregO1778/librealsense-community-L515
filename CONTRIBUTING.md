# Contributing

Keep upstream SDK functionality and existing camera restorations intact. Isolate new ports and label untested hardware clearly. Do not commit captured scans, personal images/face templates, GNSS logs, credentials, signing keys, local.properties, build outputs or caches.

Run `python scripts/release/test_publication.py` and `python scripts/release/audit_publication.py` on the staged tree. The publication check reports filenames rather than credential contents. Keep the exact upstream fixture checksum exception narrow; new camera recordings require separate explicit review. Compilation and software tests do not imply hardware validation.

Open pull requests against main. Community CI builds the native SDK and Android artifacts; the React packaging step also runs on main and manual builds. Inherited upstream CI definitions are retained under `.github/upstream-workflows` for reference. The original `.github/workflows` support files are retained; only community-release.yml is active.
