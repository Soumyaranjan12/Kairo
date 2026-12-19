# Cgotchi apps

Each app will live in its own directory and must include a validated manifest, source, build instructions and release artifact metadata.

No app package format or executable runtime has been finalized yet. Do not publish installable binaries until the firmware-side app manager and compatibility contract are implemented.

Suggested future structure:

```text
<app-id>/
├── app.json
├── README.md
├── src/
├── assets/
└── build/
```
