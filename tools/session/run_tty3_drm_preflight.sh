#!/usr/bin/env bash
set -euo pipefail

# SYSTALIA — Preflight & Watchdog TTY3 (Etapa 03.2.5.8)
# Uso manual controlado em TTY bare-metal (ex.: TTY3) sem sessão gráfica ativa.
# NUNCA executar dentro de sessão KDE/Wayland/X11 ativa.

if [[ -n "${WAYLAND_DISPLAY:-}" || -n "${DISPLAY:-}" ]]; then
  echo "[FAIL] Sessão gráfica ativa detectada (WAYLAND_DISPLAY='${WAYLAND_DISPLAY:-}' DISPLAY='${DISPLAY:-}')."
  echo "       Alterne para TTY3 (Ctrl+Alt+F3) e execute este script fora do KDE Plasma."
  exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
SYSTALIA_BIN="$REPO_ROOT/build/waylib/systalia"
LOG_FILE="/tmp/systalia-tty3-preflight.log"
RETURN_VT="${SGE_RETURN_VT:-2}"

if [[ ! -x "$SYSTALIA_BIN" ]]; then
  echo "[FAIL] Binário não encontrado ou sem permissão de execução: $SYSTALIA_BIN"
  exit 1
fi

CURRENT_VT="$(fgconsole 2>/dev/null || echo "")"
restore_vt() {
  local rc=$?
  echo "[WATCHDOG] Restaurando VT gráfico (chvt $RETURN_VT)..."
  chvt "$RETURN_VT" 2>/dev/null || true
  echo "[WATCHDOG] Finalizado (rc=$rc). Log completo em: $LOG_FILE"
}
trap restore_vt EXIT INT TERM

echo "[INFO] VT atual: ${CURRENT_VT:-desconhecido} | VT de retorno: $RETURN_VT"
echo "[INFO] Executando preflight DRM com timeout de 15s (--auto-quit-ms 8000)..."
echo "[INFO] Atalhos de emergência ativos: Ctrl+Alt+Backspace (sair) | Ctrl+Alt+F2 (retornar)"

set +e
timeout -k 3s 15s "$SYSTALIA_BIN" --backend drm --auto-quit-ms 8000 >"$LOG_FILE" 2>&1
PREFLIGHT_RC=$?
set -e

echo "[INFO] Preflight DRM encerrado com código: $PREFLIGHT_RC"
tail -n 30 "$LOG_FILE" 2>/dev/null || true
exit "$PREFLIGHT_RC"
