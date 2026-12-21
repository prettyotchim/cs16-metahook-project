#!/bin/bash
# ==============================================================================
# cs_menu.sh — Multi-Backend Interactive Launcher Menu for Linux Steam Proton
# ==============================================================================

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
IP_FILE="$SCRIPT_DIR/server_ip.txt"
FONTS_DIR="$SCRIPT_DIR/cstrike/fonts"

# 1. Enforce POSIX directory symlinks for rehlds_server under Linux/Wine
if [ -d "$SCRIPT_DIR/rehlds_server" ]; then
    [ ! -e "$SCRIPT_DIR/rehlds_server/cstrike" ] && ln -sfn ../cstrike "$SCRIPT_DIR/rehlds_server/cstrike" 2>/dev/null || true
    [ ! -e "$SCRIPT_DIR/rehlds_server/valve" ] && ln -sfn ../valve "$SCRIPT_DIR/rehlds_server/valve" 2>/dev/null || true
    [ ! -f "$SCRIPT_DIR/rehlds_server/steam_appid.txt" ] && echo "10" > "$SCRIPT_DIR/rehlds_server/steam_appid.txt" 2>/dev/null || true
fi

# 2. Auto-inject Segoe UI fonts into Proton prefix
if [ -n "${STEAM_COMPAT_DATA_PATH:-}" ]; then
    for font_dir in \
        "$STEAM_COMPAT_DATA_PATH/pfx/drive_c/windows/Fonts" \
        "$STEAM_COMPAT_DATA_PATH/pfx/drive_c/windows/fonts" \
        "$STEAM_COMPAT_DATA_PATH/pfx/drive_c/Windows/Fonts"; do
        if [ -d "$font_dir" ]; then
            if [ -d "$FONTS_DIR" ]; then
                # Install all missing Segoe UI font files (e.g. segoeui.ttf, segoeuib.ttf, etc.)
                for font_file in "$FONTS_DIR"/*.ttf; do
                    [ -f "$font_file" ] || continue
                    font_base="${font_file##*/}"
                    if [ ! -f "$font_dir/$font_base" ]; then
                        cp "$font_file" "$font_dir/$font_base" 2>/dev/null || true
                    fi
                done
            fi
            break
        fi
    done
fi

cd "$SCRIPT_DIR" || exit 1

# 3. Read saved IP with fallback
DEFAULT_IP="127.0.0.1:27015"
if [ -f "$IP_FILE" ]; then
    DEFAULT_IP=$(tr -d '[:space:]' < "$IP_FILE")
    [ -z "$DEFAULT_IP" ] && DEFAULT_IP="127.0.0.1:27015"
fi

SELECTED_MODE=""
TARGET_IP=""
USE_WIN32_GUI=0

# 4. Check for direct CLI mode flags in arguments and filter them
COUNT=$#
while [ "$COUNT" -gt 0 ]; do
    arg="$1"
    shift
    COUNT=$((COUNT - 1))
    case "$arg" in
        -local)
            SELECTED_MODE="1"
            ;;
        -connect)
            SELECTED_MODE="2"
            if [ "$COUNT" -gt 0 ] && [ "${1#-}" = "$1" ]; then
                TARGET_IP="$1"
                shift
                COUNT=$((COUNT - 1))
            fi
            ;;
        -menu)
            SELECTED_MODE="3"
            ;;
        -gui|--gui)
            USE_WIN32_GUI=1
            ;;
        *)
            case "$arg" in
                *hl.exe)
                    arg="${arg%hl.exe}cs16_launcher.exe"
                    ;;
                *cstrike.exe)
                    arg="${arg%cstrike.exe}cs16_launcher.exe"
                    ;;
                *hl.exe*)
                    arg=$(printf '%s\n' "$arg" | sed 's/hl\.exe/cs16_launcher.exe/g')
                    ;;
            esac
            set -- "$@" "$arg"
            ;;
    esac
done

# Run host GUI tools outside Steam Runtime LD_LIBRARY_PATH / LD_PRELOAD / GTK / Qt overrides
TMP_WORK_DIR="${TMPDIR:-/tmp}"
if [ ! -d "$TMP_WORK_DIR" ]; then
    TMP_WORK_DIR="${TEMP:-$SCRIPT_DIR}"
fi

run_host_dialog() {
    env -u LD_LIBRARY_PATH -u LD_PRELOAD \
        -u GTK_PATH -u GTK_MODULES -u GTK2_RC_FILES -u GTK3_MODULES \
        -u QT_PLUGIN_PATH -u QT_QPA_PLATFORMTHEME \
        -u GDK_PIXBUF_MODULE_FILE -u GDK_PIXBUF_MODULEDIR -u GIO_EXTRA_MODULES \
        "$@"
}

is_dialog_fatal_error() {
    err_path="$1"
    if [ -z "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then
        return 0
    fi
    if [ -s "$err_path" ]; then
        if grep -qiE "cannot open display|failed to open display|could not connect|no protocol specified|error while loading shared libraries|symbol lookup error|undefined symbol|segmentation fault|aborted|core dumped|cannot load|version \`.*not found|not a dynamic executable" "$err_path"; then
            return 0
        fi
    fi
    return 1
}

try_zenity() {
    command -v zenity >/dev/null 2>&1 || return 2
    err_file="$TMP_WORK_DIR/cs_menu_zenity_$$.err"
    MODE_OUT=$(run_host_dialog zenity --list \
        --title="Counter-Strike 1.6 MetaHook HD" \
        --text="Выберите режим запуска:" \
        --radiolist --column="" --column="Код" --column="Режим" \
        TRUE "1" "1. Одиночная игра с ботами (Локальный ReHLDS 27016 + MetaHookSv)" \
        FALSE "2" "2. Подключение к серверу друга (+connect IP:Port)" \
        FALSE "3" "3. Главное меню (только клиент)" \
        FALSE "4" "4. Выход" \
        --hide-column=2 --print-column=2 --height=310 --width=580 2>"$err_file")
    rc=$?

    if [ "$rc" -eq 0 ]; then
        rm -f "$err_file"
        mode_clean=$(printf '%s' "$MODE_OUT" | tr -d '[:space:]|')
        case "$mode_clean" in
            1|3)
                SELECTED_MODE="$mode_clean"
                return 0
                ;;
            4)
                return 10
                ;;
            2)
                IP_OUT=$(run_host_dialog zenity --entry \
                    --title="Подключение к серверу друга" \
                    --text="Введите IP:порт сервера друга:" \
                    --entry-text="$DEFAULT_IP" 2>"$err_file")
                ip_rc=$?
                if [ "$ip_rc" -eq 0 ]; then
                    rm -f "$err_file"
                    TARGET_IP=$(printf '%s' "$IP_OUT" | tr -d '[:space:]')
                    [ -z "$TARGET_IP" ] && TARGET_IP="$DEFAULT_IP"
                    printf '%s\n' "$TARGET_IP" > "$IP_FILE"
                    SELECTED_MODE="2"
                    return 0
                elif [ "$ip_rc" -eq 1 ] && ! is_dialog_fatal_error "$err_file"; then
                    rm -f "$err_file"
                    return 10
                fi
                rm -f "$err_file"
                return 2
                ;;
            *)
                return 2
                ;;
        esac
    elif [ "$rc" -eq 1 ] && ! is_dialog_fatal_error "$err_file"; then
        rm -f "$err_file"
        return 10
    fi

    [ -s "$err_file" ] && cat "$err_file" >&2
    rm -f "$err_file"
    return 2
}

try_kdialog() {
    command -v kdialog >/dev/null 2>&1 || return 2
    err_file="$TMP_WORK_DIR/cs_menu_kdialog_$$.err"
    MODE_OUT=$(run_host_dialog kdialog --title "Counter-Strike 1.6 MetaHook HD" \
        --radiolist "Выберите режим запуска:" \
        "1" "1. Одиночная игра с ботами (Локальный ReHLDS 27016 + MetaHookSv)" on \
        "2" "2. Подключение к серверу друга (+connect IP:Port)" off \
        "3" "3. Главное меню (только клиент)" off \
        "4" "4. Выход" off 2>"$err_file")
    rc=$?

    if [ "$rc" -eq 0 ]; then
        rm -f "$err_file"
        mode_clean=$(printf '%s' "$MODE_OUT" | tr -d '[:space:]')
        case "$mode_clean" in
            1|3)
                SELECTED_MODE="$mode_clean"
                return 0
                ;;
            4)
                return 10
                ;;
            2)
                IP_OUT=$(run_host_dialog kdialog --title "Подключение к серверу друга" \
                    --inputbox "Введите IP:порт сервера друга:" "$DEFAULT_IP" 2>"$err_file")
                ip_rc=$?
                if [ "$ip_rc" -eq 0 ]; then
                    rm -f "$err_file"
                    TARGET_IP=$(printf '%s' "$IP_OUT" | tr -d '[:space:]')
                    [ -z "$TARGET_IP" ] && TARGET_IP="$DEFAULT_IP"
                    printf '%s\n' "$TARGET_IP" > "$IP_FILE"
                    SELECTED_MODE="2"
                    return 0
                elif [ "$ip_rc" -eq 1 ] && ! is_dialog_fatal_error "$err_file"; then
                    rm -f "$err_file"
                    return 10
                fi
                rm -f "$err_file"
                return 2
                ;;
            *)
                return 2
                ;;
        esac
    elif [ "$rc" -eq 1 ] && ! is_dialog_fatal_error "$err_file"; then
        rm -f "$err_file"
        return 10
    fi

    [ -s "$err_file" ] && cat "$err_file" >&2
    rm -f "$err_file"
    return 2
}

try_yad() {
    command -v yad >/dev/null 2>&1 || return 2
    err_file="$TMP_WORK_DIR/cs_menu_yad_$$.err"
    MODE_OUT=$(run_host_dialog yad --list \
        --title="Counter-Strike 1.6 MetaHook HD" \
        --text="Выберите режим запуска:" \
        --radiolist --column="":RD --column="Код" --column="Режим" \
        TRUE "1" "1. Одиночная игра с ботами (Локальный ReHLDS 27016 + MetaHookSv)" \
        FALSE "2" "2. Подключение к серверу друга (+connect IP:Port)" \
        FALSE "3" "3. Главное меню (только клиент)" \
        FALSE "4" "4. Выход" \
        --hide-column=2 --print-column=2 --separator="" --height=310 --width=580 2>"$err_file")
    rc=$?

    if [ "$rc" -eq 0 ]; then
        rm -f "$err_file"
        mode_clean=$(printf '%s' "$MODE_OUT" | tr -d '[:space:]|')
        case "$mode_clean" in
            1|3)
                SELECTED_MODE="$mode_clean"
                return 0
                ;;
            4)
                return 10
                ;;
            2)
                IP_OUT=$(run_host_dialog yad --entry \
                    --title="Подключение к серверу друга" \
                    --text="Введите IP:порт сервера друга:" \
                    --entry-text="$DEFAULT_IP" 2>"$err_file")
                ip_rc=$?
                if [ "$ip_rc" -eq 0 ]; then
                    rm -f "$err_file"
                    TARGET_IP=$(printf '%s' "$IP_OUT" | tr -d '[:space:]')
                    [ -z "$TARGET_IP" ] && TARGET_IP="$DEFAULT_IP"
                    printf '%s\n' "$TARGET_IP" > "$IP_FILE"
                    SELECTED_MODE="2"
                    return 0
                elif [ "$ip_rc" -eq 1 ] && ! is_dialog_fatal_error "$err_file"; then
                    rm -f "$err_file"
                    return 10
                fi
                rm -f "$err_file"
                return 2
                ;;
            *)
                return 2
                ;;
        esac
    elif [ "$rc" -eq 1 ] && ! is_dialog_fatal_error "$err_file"; then
        rm -f "$err_file"
        return 10
    fi

    [ -s "$err_file" ] && cat "$err_file" >&2
    rm -f "$err_file"
    return 2
}

# 5. Multi-backend host GUI detection: zenity -> kdialog -> yad -> Win32 GUI (-gui)
if [ -z "$SELECTED_MODE" ] && [ "$USE_WIN32_GUI" -eq 0 ]; then
    for backend in try_zenity try_kdialog try_yad; do
        "$backend"
        b_rc=$?
        if [ "$b_rc" -eq 0 ]; then
            break
        elif [ "$b_rc" -eq 10 ]; then
            exit 0
        fi
    done

    if [ -z "$SELECTED_MODE" ]; then
        USE_WIN32_GUI=1
    fi
fi

# 6. Format CLI args for cs16_launcher.exe safely (preserving spaces in %command%)
if [ "$SELECTED_MODE" = "1" ]; then
    set -- "$@" -local
elif [ "$SELECTED_MODE" = "2" ]; then
    [ -z "$TARGET_IP" ] && TARGET_IP="$DEFAULT_IP"
    set -- "$@" -connect "$TARGET_IP"
    if [ -n "$TARGET_IP" ]; then
        printf '%s\n' "$TARGET_IP" > "$IP_FILE"
    fi
elif [ "$SELECTED_MODE" = "3" ]; then
    set -- "$@" -menu
elif [ "$USE_WIN32_GUI" -eq 1 ]; then
    set -- "$@" -gui
fi

# 7. Execute via Steam Proton wrapper or direct Wine / Win32 binary
LAUNCHER_EXE="$SCRIPT_DIR/cs16_launcher.exe"
if [ ! -f "$LAUNCHER_EXE" ]; then
    LAUNCHER_EXE="$SCRIPT_DIR/metahook_launcher.exe"
fi

HAS_COMMAND=0
for a in "$@"; do
    case "$a" in
        *cs16_launcher.exe*|*metahook_launcher.exe*)
            HAS_COMMAND=1
            break
            ;;
    esac
done

if [ "${CS_MENU_PRINT_CMD:-0}" = "1" ]; then
    printf 'MODE=%s GUI=%s HAS_CMD=%s\n' "$SELECTED_MODE" "$USE_WIN32_GUI" "$HAS_COMMAND"
    for a in "$@" -insecure -gl; do
        printf 'ARG:%s\n' "$a"
    done
    exit 0
fi

if [ "$HAS_COMMAND" -eq 1 ]; then
    exec "$@" -insecure -gl
else
    if command -v wine >/dev/null 2>&1; then
        exec wine "$LAUNCHER_EXE" "$@" -insecure -gl
    else
        exec "$LAUNCHER_EXE" "$@" -insecure -gl
    fi
fi
