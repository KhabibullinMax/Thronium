# Правила проекта Thronium

## Сборка и релизы

- **GitHub Actions (`.github/workflows/build.yml`)** собирает релизные артефакты под **все платформы, кроме macOS** (Windows, Linux и др.).
- **Сборка под macOS выполняется только локально** (из-за текущих проблем с облачными macOS-воркерами GitHub):
  - Использовать скрипт `./script/build_macos_local.sh [arm64|amd64|both] [--upload <release-tag>]`.
  - После локальной сборки билды должны **автоматически загружаться в GitHub Release** (`KhabibullinMax/Thronium`) через флаг `--upload <release-tag>` (использует `gh release upload ... --clobber`).
- При планировании релизов, правок CI/CD или выпуске новых версий всегда учитывать это разделение: не рассчитывать на облачную сборку macOS в GitHub Actions и закладывать локальный запуск `./script/build_macos_local.sh both --upload <release-tag>`.
