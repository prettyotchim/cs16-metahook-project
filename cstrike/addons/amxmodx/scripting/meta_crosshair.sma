#include <amxmodx>
#include <amxmisc>
#include <hamsandwich>
#include <fakemeta>
#include <cstrike>
#include <nvault>
#include <metadrawer>

#define PLUGIN_NAME    "MetaHook Custom Crosshair"
#define PLUGIN_VERSION "2.0"
#define PLUGIN_AUTHOR  "Antigravity"

// Channels for MetaDrawer DrawShape (50-59)
#define CH_DOT          50
#define CH_BAR_TOP      51
#define CH_BAR_BOTTOM   52
#define CH_BAR_LEFT     53
#define CH_BAR_RIGHT    54
#define CH_OUT_TOP      55
#define CH_OUT_BOTTOM   56
#define CH_OUT_LEFT     57
#define CH_OUT_RIGHT    58
#define CH_OUT_DOT      59

// Diagnostic channels (60-69)
#define CH_DIAG_RECT    60
#define CH_DIAG_RECT2   61
#define CH_DIAG_TEXT    62

// 0.0 means PERMANENT in metadrawer.dll (flag permanent = 1)
#define HOLD_TIME       0.0

// Available Colors
enum _:ColorData {
    COLOR_NAME[32],
    COLOR_R,
    COLOR_G,
    COLOR_B
};

new const g_Colors[][ColorData] = {
    { "Зеленый (Green)",        0,   255,   0   },
    { "Голубой (Cyan)",         0,   255, 255   },
    { "Красный (Red)",        255,    50,  50   },
    { "Желтый (Yellow)",      255,   255,   0   },
    { "Лайм (Lime)",           80,   255,  80   },
    { "Белый (White)",        255,   255, 255   },
    { "Фиолетовый (Purple)",  255,     0, 255   },
    { "Оранжевый (Orange)",   255,   140,   0   },
    { "Синий (Blue)",          30,   144, 255   }
};

#define TOTAL_COLORS sizeof(g_Colors)

// Stepping arrays for menu toggles
new const g_GapSteps[]       = { 0, 2, 4, 6, 8, 10, 12, 16, 20 };
#define TOTAL_GAPS sizeof(g_GapSteps)

new const g_LengthSteps[]    = { 0, 2, 4, 6, 8, 10, 14, 18, 24 };
#define TOTAL_LENGTHS sizeof(g_LengthSteps)

new const g_ThicknessSteps[] = { 1, 2, 3, 4, 5, 6 };
#define TOTAL_THICKNESS sizeof(g_ThicknessSteps)

new const g_DotSteps[]       = { 0, 1, 2, 3, 4, 5 };
#define TOTAL_DOTS sizeof(g_DotSteps)

// Player settings
new bool:g_bEnabled[33]
new g_iGap[33]
new g_iLength[33]
new g_iThickness[33]
new g_iDot[33]
new g_iColorIndex[33]
new g_iAlpha[33]
new bool:g_bOutline[33]
new bool:g_bSniperNoZoom[33]

// Player runtime state
new g_iScreenWidth[33]
new g_iScreenHeight[33]
new bool:g_bIsZoomed[33]
new bool:g_bIsSniper[33]

// Engine message IDs
new g_msgHideWeapon = 0

// NVault handle
new g_hVault = INVALID_HANDLE


public plugin_init()
{
    register_plugin(PLUGIN_NAME, PLUGIN_VERSION, PLUGIN_AUTHOR)

    // Chat and console commands to open the menu
    register_clcmd("say /crosshair",      "Cmd_OpenMenu")
    register_clcmd("say_team /crosshair", "Cmd_OpenMenu")
    register_clcmd("say /xhair",          "Cmd_OpenMenu")
    register_clcmd("say_team /xhair",     "Cmd_OpenMenu")
    register_clcmd("say /ch",             "Cmd_OpenMenu")
    register_clcmd("say_team /ch",        "Cmd_OpenMenu")
    register_clcmd("crosshair_menu",      "Cmd_OpenMenu")
    register_clcmd("xhair",               "Cmd_OpenMenu")

    // Diagnostic commands
    register_clcmd("say /test",           "Cmd_Test")
    register_clcmd("say_team /test",      "Cmd_Test")
    register_clcmd("crosshair_test",      "Cmd_Test")
    register_clcmd("say /clear",          "Cmd_ClearTest")
    register_clcmd("say_team /clear",     "Cmd_ClearTest")
    register_clcmd("crosshair_clear",     "Cmd_ClearTest")

    // Full diagnostic command
    register_clcmd("say /diag",           "Cmd_Diag")
    register_clcmd("say_team /diag",      "Cmd_Diag")
    register_clcmd("crosshair_diag",      "Cmd_Diag")

    // Events
    register_event("ResetHUD", "Event_ResetHUD", "be")
    register_event("CurWeapon", "Event_CurWeapon", "be", "1=1")
    register_event("DeathMsg", "Event_DeathMsg", "a")

    // FOV message hook for sniper zoom
    register_message(get_user_msgid("SetFOV"), "Msg_SetFOV")

    // HideWeapon message hook to hide default CS 1.6 crosshair
    g_msgHideWeapon = get_user_msgid("HideWeapon")
    register_message(g_msgHideWeapon, "Msg_HideWeapon")

    // Ham hooks
    RegisterHam(Ham_Spawn, "player", "fw_PlayerSpawn_Post", 1)
    RegisterHam(Ham_Killed, "player", "fw_PlayerKilled_Post", 1)

    // Open NVault storage
    g_hVault = nvault_open("metacrosshair")

    server_print("[MetaCrosshair v%s] Plugin loaded. Use /diag for diagnostics.", PLUGIN_VERSION)
}

public plugin_end()
{
    if (g_hVault != INVALID_HANDLE)
    {
        nvault_close(g_hVault)
        g_hVault = INVALID_HANDLE
    }
}

public client_putinserver(id)
{
    if (is_user_bot(id) || is_user_hltv(id))
        return

    g_bIsZoomed[id] = false
    g_bIsSniper[id] = false

    // Default resolution - will be updated later when client is fully ready
    g_iScreenWidth[id] = 3072
    g_iScreenHeight[id] = 1920

    // Set default crosshair parameters
    SetDefaultSettings(id)

    // Load saved settings from nvault
    LoadSettings(id)
}

public client_disconnected(id)
{
    remove_task(id)

    if (is_user_bot(id) || is_user_hltv(id))
        return

    SaveSettings(id)
    ClearCrosshair(id)

    g_bIsZoomed[id] = false
    g_bIsSniper[id] = false
}

SetDefaultSettings(id)
{
    g_bEnabled[id] = true
    g_iGap[id] = 4
    g_iLength[id] = 8
    g_iThickness[id] = 2
    g_iDot[id] = 2
    g_iColorIndex[id] = 0 // Green
    g_iAlpha[id] = 255
    g_bOutline[id] = true
    g_bSniperNoZoom[id] = true
}

// ========================================================
// GAME EVENTS & HOOKS
// ========================================================

public Event_ResetHUD(id)
{
    if (!is_user_connected(id) || is_user_bot(id) || is_user_hltv(id))
        return

    if (is_user_alive(id))
    {
        g_bIsZoomed[id] = false
        UpdateHideWeapon(id)
        set_task(0.5, "Task_DelayedRedraw", id)
    }
}

public fw_PlayerSpawn_Post(id)
{
    if (!is_user_connected(id) || is_user_bot(id) || is_user_hltv(id))
        return

    if (is_user_alive(id))
    {
        g_bIsZoomed[id] = false
        UpdateHideWeapon(id)
        set_task(0.3, "Task_DelayedRedraw", id)
    }
}

public Task_DelayedRedraw(id)
{
    if (!is_user_connected(id) || is_user_bot(id) || is_user_hltv(id) || !is_user_alive(id))
        return

    UpdateHideWeapon(id)
    RedrawCrosshair(id)
}

public Event_DeathMsg()
{
    new victim = read_data(2)
    if (victim >= 1 && victim <= 32 && is_user_connected(victim) && !is_user_bot(victim) && !is_user_hltv(victim))
    {
        remove_task(victim)
        ClearCrosshair(victim)
    }
}

public fw_PlayerKilled_Post(victim, attacker, shouldgib)
{
    if (victim >= 1 && victim <= 32 && is_user_connected(victim) && !is_user_bot(victim) && !is_user_hltv(victim))
    {
        remove_task(victim)
        ClearCrosshair(victim)
    }
}

public Event_CurWeapon(id)
{
    if (!is_user_connected(id) || is_user_bot(id) || !is_user_alive(id))
        return

    new weaponId = read_data(2)
    new bool:isSniper = (weaponId == CSW_AWP || weaponId == CSW_SCOUT || weaponId == CSW_G3SG1 || weaponId == CSW_SG550)

    if (g_bIsSniper[id] != isSniper)
    {
        g_bIsSniper[id] = isSniper
        RedrawCrosshair(id)
    }
}

public Msg_SetFOV(msg_id, msg_dest, id)
{
    if (!is_user_connected(id) || is_user_bot(id) || !is_user_alive(id))
        return PLUGIN_CONTINUE

    new fov = get_msg_arg_int(1)
    new bool:zoomed = (fov > 0 && fov < 90)

    if (g_bIsZoomed[id] != zoomed)
    {
        g_bIsZoomed[id] = zoomed
        RedrawCrosshair(id)
    }

    return PLUGIN_CONTINUE
}

public Msg_HideWeapon(msg_id, msg_dest, id)
{
    if (!is_user_connected(id) || is_user_bot(id) || is_user_hltv(id))
        return PLUGIN_CONTINUE

    if (g_bEnabled[id])
    {
        new flags = get_msg_arg_int(1)
        set_msg_arg_int(1, ARG_BYTE, flags | (1<<6))
    }

    return PLUGIN_CONTINUE
}

UpdateHideWeapon(id)
{
    if (!is_user_connected(id) || is_user_bot(id) || is_user_hltv(id))
        return

    message_begin(MSG_ONE_UNRELIABLE, g_msgHideWeapon, _, id)
    write_byte(g_bEnabled[id] ? (1<<6) : 0)
    message_end()
}

// ========================================================
// DRAWING ENGINE (MetaDrawer)
// ========================================================

public RedrawCrosshair(id)
{
    if (!is_user_connected(id) || is_user_bot(id) || is_user_hltv(id))
        return

    // If disabled or dead, clear drawings
    if (!g_bEnabled[id] || !is_user_alive(id))
    {
        ClearCrosshair(id)
        UpdateHideWeapon(id)
        return
    }

    // Hide standard crosshair via HideWeapon message
    UpdateHideWeapon(id)

    // If currently zoomed in with sniper optics, hide custom crosshair
    if (g_bIsZoomed[id])
    {
        ClearCrosshair(id)
        return
    }

    // If holding a sniper rifle and user opted out of No-Zoom crosshair, hide it
    if (g_bIsSniper[id] && !g_bSniperNoZoom[id])
    {
        ClearCrosshair(id)
        return
    }

    new curSw = md_getscreenwidth(id)
    new curSh = md_getscreenheight(id)
    if (curSw > 0) g_iScreenWidth[id] = curSw
    if (curSh > 0) g_iScreenHeight[id] = curSh

    new sw = g_iScreenWidth[id]
    new sh = g_iScreenHeight[id]
    if (sw <= 0) sw = 1920
    if (sh <= 0) sh = 1080

    new Float:fSw = float(sw)
    new Float:fSh = float(sh)

    new r = g_Colors[g_iColorIndex[id]][COLOR_R]
    new g = g_Colors[g_iColorIndex[id]][COLOR_G]
    new b = g_Colors[g_iColorIndex[id]][COLOR_B]
    new a = g_iAlpha[id]

    new gap = g_iGap[id]
    new len = g_iLength[id]
    new th  = g_iThickness[id]
    new dot = g_iDot[id]
    new bool:outline = g_bOutline[id]

    new Float:fCenterX = 50.0
    new Float:fCenterY = 50.0
    new Float:fx, Float:fy

    // 1. CENTER DOT
    if (dot > 0)
    {
        if (outline)
        {
            md_drawrectangle(id, CH_OUT_DOT, dot + 2, dot + 2, fCenterX, fCenterY, 1, 1, 0, 0, 0, a, 0.0, 0.0, HOLD_TIME, 0)
        }
        else
        {
            md_removedrawing(id, DRAW_SHAPE, CH_OUT_DOT)
        }

        md_drawrectangle(id, CH_DOT, dot, dot, fCenterX, fCenterY, 1, 1, r, g, b, a, 0.0, 0.0, HOLD_TIME, 0)
    }
    else
    {
        md_removedrawing(id, DRAW_SHAPE, CH_DOT)
        md_removedrawing(id, DRAW_SHAPE, CH_OUT_DOT)
    }

    // 2. FOUR CROSSHAIR BARS (Top, Bottom, Left, Right)
    if (len > 0)
    {
        // --- TOP BAR ---
        if (outline)
        {
            fy = fCenterY - ((float(gap + len + 1) / fSh) * 100.0)
            md_drawrectangle(id, CH_OUT_TOP, th + 2, len + 2, fCenterX, fy, 1, 0, 0, 0, 0, a, 0.0, 0.0, HOLD_TIME, 0)
        }
        else
        {
            md_removedrawing(id, DRAW_SHAPE, CH_OUT_TOP)
        }
        fy = fCenterY - ((float(gap + len) / fSh) * 100.0)
        md_drawrectangle(id, CH_BAR_TOP, th, len, fCenterX, fy, 1, 0, r, g, b, a, 0.0, 0.0, HOLD_TIME, 0)

        // --- BOTTOM BAR ---
        if (outline)
        {
            fy = fCenterY + ((float(gap - 1) / fSh) * 100.0)
            md_drawrectangle(id, CH_OUT_BOTTOM, th + 2, len + 2, fCenterX, fy, 1, 0, 0, 0, 0, a, 0.0, 0.0, HOLD_TIME, 0)
        }
        else
        {
            md_removedrawing(id, DRAW_SHAPE, CH_OUT_BOTTOM)
        }
        fy = fCenterY + ((float(gap) / fSh) * 100.0)
        md_drawrectangle(id, CH_BAR_BOTTOM, th, len, fCenterX, fy, 1, 0, r, g, b, a, 0.0, 0.0, HOLD_TIME, 0)

        // --- LEFT BAR ---
        if (outline)
        {
            fx = fCenterX - ((float(gap + len + 1) / fSw) * 100.0)
            md_drawrectangle(id, CH_OUT_LEFT, len + 2, th + 2, fx, fCenterY, 0, 1, 0, 0, 0, a, 0.0, 0.0, HOLD_TIME, 0)
        }
        else
        {
            md_removedrawing(id, DRAW_SHAPE, CH_OUT_LEFT)
        }
        fx = fCenterX - ((float(gap + len) / fSw) * 100.0)
        md_drawrectangle(id, CH_BAR_LEFT, len, th, fx, fCenterY, 0, 1, r, g, b, a, 0.0, 0.0, HOLD_TIME, 0)

        // --- RIGHT BAR ---
        if (outline)
        {
            fx = fCenterX + ((float(gap - 1) / fSw) * 100.0)
            md_drawrectangle(id, CH_OUT_RIGHT, len + 2, th + 2, fx, fCenterY, 0, 1, 0, 0, 0, a, 0.0, 0.0, HOLD_TIME, 0)
        }
        else
        {
            md_removedrawing(id, DRAW_SHAPE, CH_OUT_RIGHT)
        }
        fx = fCenterX + ((float(gap) / fSw) * 100.0)
        md_drawrectangle(id, CH_BAR_RIGHT, len, th, fx, fCenterY, 0, 1, r, g, b, a, 0.0, 0.0, HOLD_TIME, 0)
    }
    else
    {
        // Length is 0 (Dot only mode)
        md_removedrawing(id, DRAW_SHAPE, CH_BAR_TOP)
        md_removedrawing(id, DRAW_SHAPE, CH_BAR_BOTTOM)
        md_removedrawing(id, DRAW_SHAPE, CH_BAR_LEFT)
        md_removedrawing(id, DRAW_SHAPE, CH_BAR_RIGHT)
        md_removedrawing(id, DRAW_SHAPE, CH_OUT_TOP)
        md_removedrawing(id, DRAW_SHAPE, CH_OUT_BOTTOM)
        md_removedrawing(id, DRAW_SHAPE, CH_OUT_LEFT)
        md_removedrawing(id, DRAW_SHAPE, CH_OUT_RIGHT)
    }
}

public ClearCrosshair(id)
{
    if (!is_user_connected(id) || is_user_bot(id) || is_user_hltv(id))
        return

    md_removedrawing(id, DRAW_SHAPE, CH_DOT)
    md_removedrawing(id, DRAW_SHAPE, CH_BAR_TOP)
    md_removedrawing(id, DRAW_SHAPE, CH_BAR_BOTTOM)
    md_removedrawing(id, DRAW_SHAPE, CH_BAR_LEFT)
    md_removedrawing(id, DRAW_SHAPE, CH_BAR_RIGHT)
    md_removedrawing(id, DRAW_SHAPE, CH_OUT_TOP)
    md_removedrawing(id, DRAW_SHAPE, CH_OUT_BOTTOM)
    md_removedrawing(id, DRAW_SHAPE, CH_OUT_LEFT)
    md_removedrawing(id, DRAW_SHAPE, CH_OUT_RIGHT)
    md_removedrawing(id, DRAW_SHAPE, CH_OUT_DOT)
}

// ========================================================
// DIAGNOSTIC COMMANDS
// ========================================================

public Cmd_Test(id)
{
    if (!is_user_connected(id) || is_user_bot(id))
        return PLUGIN_HANDLED

    g_bEnabled[id] = true
    g_bIsZoomed[id] = false

    // Test 1: BIG RED rectangle 80x80 at center (50.0, 50.0)
    md_drawrectangle(id, CH_DIAG_RECT, 80, 80, 50.0, 50.0, 1, 1, 255, 0, 0, 255, 0.0, 0.0, 0.0, 0)

    // Also redraw custom crosshair
    RedrawCrosshair(id)

    client_print(id, print_chat, "[MetaCrosshair TEST] RED 80x80 box sent to center! Enabled=%d", g_bEnabled[id])
    client_print(id, print_console, "===== MetaCrosshair TEST =====")
    client_print(id, print_console, "Stored resolution: %d x %d", g_iScreenWidth[id], g_iScreenHeight[id])
    client_print(id, print_console, "Enabled: %d, Zoomed: %d", g_bEnabled[id], g_bIsZoomed[id])
    client_print(id, print_console, "MetaDrawer user msg id: %d", get_user_msgid("MetaDrawer"))
    client_print(id, print_console, "==============================")

    return PLUGIN_HANDLED
}

public Cmd_ClearTest(id)
{
    if (!is_user_connected(id) || is_user_bot(id))
        return PLUGIN_HANDLED

    md_removedrawing(id, DRAW_SHAPE, CH_DIAG_RECT)
    md_removedrawing(id, DRAW_SHAPE, CH_DIAG_RECT2)
    client_print(id, print_chat, "[MetaCrosshair] Test drawings cleared.")
    return PLUGIN_HANDLED
}

public Cmd_Diag(id)
{
    if (!is_user_connected(id) || is_user_bot(id))
        return PLUGIN_HANDLED

    client_print(id, print_console, "")
    client_print(id, print_console, "========== MetaCrosshair FULL DIAGNOSTIC ==========")
    
    // Check message ID for MetaDrawer
    new msgMetaDrawer = get_user_msgid("MetaDrawer")
    
    client_print(id, print_console, "[MSG] MetaDrawer user message id = %d", msgMetaDrawer)
    
    if (msgMetaDrawer == 0)
    {
        client_print(id, print_console, "[ERROR] MetaDrawer message NOT REGISTERED!")
        client_print(id, print_chat, "[MetaCrosshair] ОШИБКА: MetaDrawer msg=0! Модуль metadrawer_amxx не загружен!")
    }
    else
    {
        client_print(id, print_console, "[OK] MetaDrawer message registered (id=%d)", msgMetaDrawer)
        client_print(id, print_chat, "[MetaCrosshair] MetaDrawer msg id = %d (OK)", msgMetaDrawer)
    }
    
    // Send test rectangle 100x100 bright red at center
    md_drawrectangle(id, CH_DIAG_RECT, 100, 100, 50.0, 50.0, 1, 1, 255, 0, 0, 255, 0.0, 0.0, 0.0, 0)
    client_print(id, print_console, "[TEST] DrawShape: 100x100 RED rect at (50.0, 50.0)")
    client_print(id, print_console, "=================================================")

    return PLUGIN_HANDLED
}

// ========================================================
// MENU SYSTEM
// ========================================================

public Cmd_OpenMenu(id)
{
    if (!is_user_connected(id) || is_user_bot(id))
        return PLUGIN_HANDLED

    ShowCrosshairMenu(id)
    return PLUGIN_HANDLED
}

ShowCrosshairMenu(id)
{
    new title[128]
    formatex(title, charsmax(title), "\y[MetaCrosshair] \wНастройки прицела^n\dРазрешение: %d x %d", g_iScreenWidth[id], g_iScreenHeight[id])
    new menu = menu_create(title, "MenuHandler_Main")

    new item[128]

    // 1. Status
    formatex(item, charsmax(item), "Прицел: %s", g_bEnabled[id] ? "\y[ВКЛЮЧЕН]" : "\r[ВЫКЛЮЧЕН]")
    menu_additem(menu, item, "1")

    // 2. Gap
    formatex(item, charsmax(item), "Зазор в центре (Gap): \y%d px", g_iGap[id])
    menu_additem(menu, item, "2")

    // 3. Length
    if (g_iLength[id] == 0)
        formatex(item, charsmax(item), "Длина линий (Length): \r0 px \d(Только точка)")
    else
        formatex(item, charsmax(item), "Длина линий (Length): \y%d px", g_iLength[id])
    menu_additem(menu, item, "3")

    // 4. Thickness
    formatex(item, charsmax(item), "Толщина линий (Thickness): \y%d px", g_iThickness[id])
    menu_additem(menu, item, "4")

    // 5. Center Dot
    if (g_iDot[id] == 0)
        formatex(item, charsmax(item), "Центральная точка (Dot): \d[Выкл]")
    else
        formatex(item, charsmax(item), "Центральная точка (Dot): \y%d px", g_iDot[id])
    menu_additem(menu, item, "5")

    // 6. Color
    formatex(item, charsmax(item), "Цвет прицела: \y%s \w>", g_Colors[g_iColorIndex[id]][COLOR_NAME])
    menu_additem(menu, item, "6")

    // 7. Outline
    formatex(item, charsmax(item), "Контрастная обводка: %s", g_bOutline[id] ? "\y[Вкл - 1px черная]" : "\d[Выкл]")
    menu_additem(menu, item, "7")

    // 8. Presets & Options
    menu_additem(menu, "\wГотовые пресеты (CS:GO, Valorant, etc.) \y>", "8")

    // 9. Run diagnostic
    menu_additem(menu, "\dДиагностика MetaDrawer \y(/diag)", "9")

    menu_setprop(menu, MPROP_EXIT, MEXIT_ALL)
    menu_display(id, menu, 0)
}

public MenuHandler_Main(id, menu, item)
{
    if (item == MENU_EXIT || !is_user_connected(id) || is_user_bot(id))
    {
        menu_destroy(menu)
        return PLUGIN_HANDLED
    }

    new data[6], name[64], access, callback
    menu_item_getinfo(menu, item, access, data, charsmax(data), name, charsmax(name), callback)
    new key = str_to_num(data)
    menu_destroy(menu)

    switch (key)
    {
        case 1: // Toggle Enabled
        {
            g_bEnabled[id] = !g_bEnabled[id]
        }
        case 2: // Step Gap
        {
            new curIdx = 0
            for (new i = 0; i < TOTAL_GAPS; i++)
            {
                if (g_GapSteps[i] == g_iGap[id])
                {
                    curIdx = i
                    break
                }
            }
            curIdx = (curIdx + 1) % TOTAL_GAPS
            g_iGap[id] = g_GapSteps[curIdx]
        }
        case 3: // Step Length
        {
            new curIdx = 0
            for (new i = 0; i < TOTAL_LENGTHS; i++)
            {
                if (g_LengthSteps[i] == g_iLength[id])
                {
                    curIdx = i
                    break
                }
            }
            curIdx = (curIdx + 1) % TOTAL_LENGTHS
            g_iLength[id] = g_LengthSteps[curIdx]

            if (g_iLength[id] == 0 && g_iDot[id] == 0)
                g_iDot[id] = 2
        }
        case 4: // Step Thickness
        {
            new curIdx = 0
            for (new i = 0; i < TOTAL_THICKNESS; i++)
            {
                if (g_ThicknessSteps[i] == g_iThickness[id])
                {
                    curIdx = i
                    break
                }
            }
            curIdx = (curIdx + 1) % TOTAL_THICKNESS
            g_iThickness[id] = g_ThicknessSteps[curIdx]
        }
        case 5: // Step Dot
        {
            new curIdx = 0
            for (new i = 0; i < TOTAL_DOTS; i++)
            {
                if (g_DotSteps[i] == g_iDot[id])
                {
                    curIdx = i
                    break
                }
            }
            curIdx = (curIdx + 1) % TOTAL_DOTS
            g_iDot[id] = g_DotSteps[curIdx]

            if (g_iDot[id] == 0 && g_iLength[id] == 0)
                g_iLength[id] = 8
        }
        case 6: // Open Color Submenu
        {
            ShowColorMenu(id)
            return PLUGIN_HANDLED
        }
        case 7: // Toggle Outline
        {
            g_bOutline[id] = !g_bOutline[id]
        }
        case 8: // Open Presets Submenu
        {
            ShowPresetsMenu(id)
            return PLUGIN_HANDLED
        }
        case 9: // Run diagnostic
        {
            Cmd_Diag(id)
            return PLUGIN_HANDLED
        }
    }

    // Apply changes immediately and re-open menu
    if (is_user_alive(id))
        RedrawCrosshair(id)
    SaveSettings(id)
    ShowCrosshairMenu(id)

    return PLUGIN_HANDLED
}

// --- COLOR SUBMENU ---
ShowColorMenu(id)
{
    new title[128]
    formatex(title, charsmax(title), "\y[MetaCrosshair] \wВыберите цвет прицела:")
    new menu = menu_create(title, "MenuHandler_Color")

    new item[64], sNum[4]
    for (new i = 0; i < TOTAL_COLORS; i++)
    {
        num_to_str(i, sNum, charsmax(sNum))
        if (i == g_iColorIndex[id])
            formatex(item, charsmax(item), "\y%s \d[Выбран]", g_Colors[i][COLOR_NAME])
        else
            formatex(item, charsmax(item), "%s", g_Colors[i][COLOR_NAME])
        menu_additem(menu, item, sNum)
    }

    menu_setprop(menu, MPROP_EXIT, MEXIT_ALL)
    menu_display(id, menu, 0)
}

public MenuHandler_Color(id, menu, item)
{
    if (item == MENU_EXIT || !is_user_connected(id) || is_user_bot(id))
    {
        menu_destroy(menu)
        ShowCrosshairMenu(id)
        return PLUGIN_HANDLED
    }

    new data[6], name[64], access, callback
    menu_item_getinfo(menu, item, access, data, charsmax(data), name, charsmax(name), callback)
    new colorIdx = str_to_num(data)
    menu_destroy(menu)

    if (colorIdx >= 0 && colorIdx < TOTAL_COLORS)
    {
        g_iColorIndex[id] = colorIdx
        if (is_user_alive(id))
            RedrawCrosshair(id)
        SaveSettings(id)
    }

    ShowCrosshairMenu(id)
    return PLUGIN_HANDLED
}

// --- PRESETS SUBMENU ---
ShowPresetsMenu(id)
{
    new title[128]
    formatex(title, charsmax(title), "\y[MetaCrosshair] \wГотовые пресеты прицелов:")
    new menu = menu_create(title, "MenuHandler_Presets")

    menu_additem(menu, "1. \yCS:GO Classic \d(Зеленый, gap 4, len 8, th 2, обводка)", "1")
    menu_additem(menu, "2. \yValorant Cyan Dot \d(Голубой, только 2px точка, с обводкой)", "2")
    menu_additem(menu, "3. \yMicro-Cross \d(Лайм, мини-крестик, gap 2, len 4, th 1)", "3")
    menu_additem(menu, "4. \yWide CS 1.6 \d(Зеленый, gap 8, len 10, th 2)", "4")
    menu_additem(menu, "5. \ySniper No-Zoom Red \d(Красный, gap 2, len 6, точка 2px)", "5")

    menu_setprop(menu, MPROP_EXIT, MEXIT_ALL)
    menu_display(id, menu, 0)
}

public MenuHandler_Presets(id, menu, item)
{
    if (item == MENU_EXIT || !is_user_connected(id) || is_user_bot(id))
    {
        menu_destroy(menu)
        ShowCrosshairMenu(id)
        return PLUGIN_HANDLED
    }

    new data[6], name[64], access, callback
    menu_item_getinfo(menu, item, access, data, charsmax(data), name, charsmax(name), callback)
    new preset = str_to_num(data)
    menu_destroy(menu)

    switch (preset)
    {
        case 1: // CS:GO Classic
        {
            g_bEnabled[id] = true
            g_iColorIndex[id] = 0 // Green
            g_iGap[id] = 4
            g_iLength[id] = 8
            g_iThickness[id] = 2
            g_iDot[id] = 0
            g_bOutline[id] = true
            client_print(id, print_chat, "[MetaCrosshair] Применен пресет: CS:GO Classic")
        }
        case 2: // Valorant Cyan Dot
        {
            g_bEnabled[id] = true
            g_iColorIndex[id] = 1 // Cyan
            g_iGap[id] = 0
            g_iLength[id] = 0
            g_iThickness[id] = 1
            g_iDot[id] = 3
            g_bOutline[id] = true
            client_print(id, print_chat, "[MetaCrosshair] Применен пресет: Valorant Cyan Dot")
        }
        case 3: // Micro-Cross
        {
            g_bEnabled[id] = true
            g_iColorIndex[id] = 4 // Lime
            g_iGap[id] = 2
            g_iLength[id] = 4
            g_iThickness[id] = 1
            g_iDot[id] = 0
            g_bOutline[id] = false
            client_print(id, print_chat, "[MetaCrosshair] Применен пресет: Micro-Cross")
        }
        case 4: // Wide CS 1.6
        {
            g_bEnabled[id] = true
            g_iColorIndex[id] = 0 // Green
            g_iGap[id] = 8
            g_iLength[id] = 10
            g_iThickness[id] = 2
            g_iDot[id] = 0
            g_bOutline[id] = false
            client_print(id, print_chat, "[MetaCrosshair] Применен пресет: Wide CS 1.6")
        }
        case 5: // Sniper No-Zoom Red
        {
            g_bEnabled[id] = true
            g_iColorIndex[id] = 2 // Red
            g_iGap[id] = 2
            g_iLength[id] = 6
            g_iThickness[id] = 2
            g_iDot[id] = 2
            g_bOutline[id] = true
            g_bSniperNoZoom[id] = true
            client_print(id, print_chat, "[MetaCrosshair] Применен пресет: Sniper No-Zoom Red")
        }
    }

    if (is_user_alive(id))
        RedrawCrosshair(id)
    SaveSettings(id)
    ShowCrosshairMenu(id)

    return PLUGIN_HANDLED
}

// ========================================================
// PERSISTENCE (NVault)
// ========================================================

LoadSettings(id)
{
    if (g_hVault == INVALID_HANDLE || !is_user_connected(id) || is_user_bot(id))
        return

    new authid[36]
    get_user_authid(id, authid, charsmax(authid))

    if (equal(authid, "BOT") || equal(authid, "VALVE_ID_LAN") || authid[0] == EOS)
        get_user_name(id, authid, charsmax(authid))

    new vaultData[128]
    if (nvault_get(g_hVault, authid, vaultData, charsmax(vaultData)))
    {
        new sEnabled[4], sGap[6], sLen[6], sTh[6], sDot[6], sColor[6], sAlpha[6], sOutline[4], sSniper[4]
        parse(vaultData, 
            sEnabled, charsmax(sEnabled),
            sGap, charsmax(sGap),
            sLen, charsmax(sLen),
            sTh, charsmax(sTh),
            sDot, charsmax(sDot),
            sColor, charsmax(sColor),
            sAlpha, charsmax(sAlpha),
            sOutline, charsmax(sOutline),
            sSniper, charsmax(sSniper)
        )

        g_bEnabled[id] = bool:str_to_num(sEnabled)
        g_iGap[id] = str_to_num(sGap)
        g_iLength[id] = str_to_num(sLen)
        g_iThickness[id] = str_to_num(sTh)
        g_iDot[id] = str_to_num(sDot)
        g_iColorIndex[id] = str_to_num(sColor)
        g_iAlpha[id] = str_to_num(sAlpha)
        g_bOutline[id] = bool:str_to_num(sOutline)
        g_bSniperNoZoom[id] = bool:str_to_num(sSniper)

        // Safety clamps
        if (g_iThickness[id] < 1) g_iThickness[id] = 2
        if (g_iColorIndex[id] < 0 || g_iColorIndex[id] >= TOTAL_COLORS) g_iColorIndex[id] = 0
        if (g_iAlpha[id] <= 0) g_iAlpha[id] = 255
    }
}

SaveSettings(id)
{
    if (g_hVault == INVALID_HANDLE || !is_user_connected(id) || is_user_bot(id))
        return

    new authid[36]
    get_user_authid(id, authid, charsmax(authid))

    if (equal(authid, "BOT") || equal(authid, "VALVE_ID_LAN") || authid[0] == EOS)
        get_user_name(id, authid, charsmax(authid))

    new vaultData[128]
    formatex(vaultData, charsmax(vaultData), "%d %d %d %d %d %d %d %d %d",
        g_bEnabled[id] ? 1 : 0,
        g_iGap[id],
        g_iLength[id],
        g_iThickness[id],
        g_iDot[id],
        g_iColorIndex[id],
        g_iAlpha[id],
        g_bOutline[id] ? 1 : 0,
        g_bSniperNoZoom[id] ? 1 : 0
    )

    nvault_set(g_hVault, authid, vaultData)
}
