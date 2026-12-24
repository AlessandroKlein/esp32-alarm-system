#!/usr/bin/env bash
###############################################################################
# github-release-agent.sh
# ======================
# Subagente genérico para subir cambios a GitHub, crear releases y adjuntar
# binarios. Diseñado para usarse en cualquier proyecto ESP-IDF/PlatformIO.
#
# Uso:
#   ./scripts/github-release-agent.sh [version] [binary_paths...]
#
# Ejemplos:
#   ./scripts/github-release-agent.sh v1.0.0 .pio/build/esp32/firmware.bin
#   ./scripts/github-release-agent.sh v2.1.0 .pio/build/esp32/firmware.bin .pio/build/esp32/bootloader.bin
#
# Variables de entorno opcionales:
#   GITHUB_REPO       - owner/repo (se detecta automáticamente si hay remote origin)
#   GITHUB_TOKEN      - token de GitHub (si gh no está autenticado)
#   RELEASE_TITLE     - título del release (default: "Release <version>")
#   RELEASE_NOTES     - ruta a archivo con notas (opcional)
#   DRAFT             - "true" para crear release como borrador
#   PRERELEASE        - "true" para marcar como prerelease
#
# Requisitos:
#   - git configurado con remote origin
#   - gh CLI autenticado (gh auth login)
###############################################################################
set -euo pipefail

# ---------------------------------------------------------------------------
# Colores para output
# ---------------------------------------------------------------------------
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

log_info()  { echo -e "${BLUE}[INFO]${NC}  $*"; }
log_ok()    { echo -e "${GREEN}[OK]${NC}    $*"; }
log_warn()  { echo -e "${YELLOW}[WARN]${NC}  $*"; }
log_error() { echo -e "${RED}[ERROR]${NC} $*"; }

# ---------------------------------------------------------------------------
# Detectar repositorio
# ---------------------------------------------------------------------------
detect_repo() {
    if ! git rev-parse --is-inside-work-tree >/dev/null 2>&1; then
        log_error "No estamos dentro de un repositorio git"
        exit 1
    fi

    local remote
    remote=$(git remote get-url origin 2>/dev/null || true)
    if [[ -z "$remote" ]]; then
        log_error "No hay remote 'origin' configurado"
        exit 1
    fi

    # Convertir URL a owner/repo
    if [[ "$remote" =~ github.com[:/]([^/]+)/([^/]+)(\.git)?$ ]]; then
        GITHUB_REPO="${BASH_REMATCH[1]}/${BASH_REMATCH[2]%.git}"
    else
        log_error "No se pudo detectar owner/repo de: $remote"
        exit 1
    fi

    log_info "Repositorio detectado: $GITHUB_REPO"
}

# ---------------------------------------------------------------------------
# Verificar prerequisitos
# ---------------------------------------------------------------------------
check_prerequisites() {
    local missing=0

    if ! command -v gh >/dev/null 2>&1; then
        log_error "gh CLI no está instalado. Instala desde: https://cli.github.com/"
        missing=1
    fi

    if ! command -v git >/dev/null 2>&1; then
        log_error "git no está instalado"
        missing=1
    fi

    if [[ $missing -eq 1 ]]; then
        exit 1
    fi

    # Verificar autenticación de gh
    if ! gh auth status >/dev/null 2>&1; then
        log_error "gh no está autenticado. Ejecuta: gh auth login"
        exit 1
    fi

    log_ok "Prerequisitos verificados"
}

# ---------------------------------------------------------------------------
# Verificar estado de git y hacer commit si hay cambios
# ---------------------------------------------------------------------------
commit_changes() {
    local version="$1"

    if git status --porcelain | grep -q .; then
        log_info "Hay cambios sin commitear. Haciendo commit..."
        git add -A

        local msg
        msg="chore: prepare release $version

Auto-generado por github-release-agent.sh
- Cambios listos para release $version"
        git commit -m "$msg"
        log_ok "Commit creado"
    else
        log_info "No hay cambios pendientes de commit"
    fi
}

# ---------------------------------------------------------------------------
# Push a GitHub
# ---------------------------------------------------------------------------
push_to_github() {
    local branch
    branch=$(git branch --show-current 2>/dev/null || echo "main")

    log_info "Pusheando a origin/$branch..."
    git push origin "$branch"
    log_ok "Push completado"
}

# ---------------------------------------------------------------------------
# Crear tag y release en GitHub
# ---------------------------------------------------------------------------
create_release() {
    local version="$1"
    shift
    local binaries=("$@")

    local tag="$version"
    # Si el version no empieza con v, agregarlo
    if [[ ! "$tag" =~ ^v ]]; then
        tag="v$tag"
    fi

    # Verificar si el tag ya existe
    if git rev-parse "$tag" >/dev/null 2>&1; then
        log_warn "El tag $tag ya existe localmente"
        if gh release view "$tag" >/dev/null 2>&1; then
            log_warn "El release $tag ya existe en GitHub. Se actualizará."
            UPDATE_MODE="true"
        else
            log_error "El tag $tag existe localmente pero no en remoto. Borra el tag local y vuelve a intentar."
            exit 1
        fi
    else
        UPDATE_MODE="false"
        log_info "Creando tag $tag..."
        git tag "$tag"
        git push origin "$tag"
        log_ok "Tag $tag creado y pusheado"
    fi

    # Título del release
    local title
    title="${RELEASE_TITLE:-Release $version}"

    # Notas del release
    local notes_flag=()
    if [[ -n "${RELEASE_NOTES:-}" ]] && [[ -f "$RELEASE_NOTES" ]]; then
        notes_flag=(-F "body=@$RELEASE_NOTES")
    else
        notes_flag=(-F "body=Release automático generado por github-release-agent.sh para $version")
    fi

    local draft_flag=()
    if [[ "${DRAFT:-false}" == "true" ]]; then
        draft_flag=(--draft)
    fi

    local prerelease_flag=()
    if [[ "${PRERELEASE:-false}" == "true" ]]; then
        prerelease_flag=(--prerelease)
    fi

    if [[ "$UPDATE_MODE" == "true" ]]; then
        log_info "Actualizando release existente $tag..."
        gh release edit "$tag" \
            --title "$title" \
            "${notes_flag[@]}" \
            "${draft_flag[@]}" \
            "${prerelease_flag[@]}" \
            2>&1 || log_warn "No se pudo editar el release, continuando..."
    else
        log_info "Creando release $tag en GitHub..."
        gh release create "$tag" \
            --title "$title" \
            "${notes_flag[@]}" \
            "${draft_flag[@]}" \
            "${prerelease_flag[@]}" \
            2>&1
        log_ok "Release $tag creado"
    fi

    # Adjuntar binarios
    if [[ ${#binaries[@]} -gt 0 ]]; then
        for bin in "${binaries[@]}"; do
            if [[ -f "$bin" ]]; then
                log_info "Adjuntando binario: $bin"
                gh release upload "$tag" "$bin" --clobber 2>&1
                log_ok "Binario adjuntado: $bin"
            else
                log_warn "Binario no encontrado (saltado): $bin"
            fi
        done
    else
        log_warn "No se especificaron binarios para adjuntar"
    fi

    # Mostrar URL del release
    local release_url
    release_url=$(gh release view "$tag" --json url -q .url 2>/dev/null || echo "https://github.com/$GITHUB_REPO/releases/tag/$tag")
    log_ok "Release disponible en: $release_url"
    echo "$release_url" > .github-release-url 2>/dev/null || true
}

# ---------------------------------------------------------------------------
# Main
# ---------------------------------------------------------------------------
main() {
    local version="${1:-}"
    shift || true
    local binaries=("$@")

    if [[ -z "$version" ]]; then
        log_error "Uso: $0 <version> [binary_paths...]"
        log_error "Ejemplo: $0 v1.0.0 .pio/build/esp32/firmware.bin"
        exit 1
    fi

    echo "=============================================="
    echo "  GitHub Release Agent"
    echo "=============================================="
    echo ""

    detect_repo
    check_prerequisites
    commit_changes "$version"
    push_to_github
    create_release "$version" "${binaries[@]}"

    echo ""
    echo "=============================================="
    log_ok "Proceso completado exitosamente"
    echo "=============================================="
}

main "$@"
