#include "holiday_art.h"
#include "holiday_sixel.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#ifndef ENABLE_VIRTUAL_TERMINAL_INPUT
#define ENABLE_VIRTUAL_TERMINAL_INPUT 0x0200
#endif

enum { FRAME_MS = 75, REPLY_TIMEOUT_MS = 900 };

typedef struct {
    HANDLE input;
    HANDLE output;
    DWORD input_mode;
    DWORD output_mode;
    int cell_width;
    int cell_height;
    int sixel;
    int quit;
    char reply[96];
    size_t reply_length;
    DWORD escape_time;
} Terminal;

static volatile LONG interrupted;

static BOOL WINAPI on_interrupt(DWORD event)
{
    if (event == CTRL_C_EVENT || event == CTRL_BREAK_EVENT) {
        InterlockedExchange(&interrupted, 1);
        return TRUE;
    }
    return FALSE;
}

static int send_bytes(HANDLE output, const char *bytes, size_t length)
{
    while (length > 0) {
        DWORD chunk = length > 32768 ? 32768u : (DWORD)length;
        DWORD written;
        if (!WriteFile(output, bytes, chunk, &written, NULL) || written == 0) {
            return 0;
        }
        bytes += written;
        length -= written;
    }
    return 1;
}

static int send_text(HANDLE output, const char *text)
{
    return send_bytes(output, text, strlen(text));
}

static void parse_reply(Terminal *terminal)
{
    terminal->reply[terminal->reply_length] = '\0';
    const char *reply = terminal->reply + 2;
    char final = terminal->reply[terminal->reply_length - 1];

    if (final == 't') {
        int height;
        int width;
        if (sscanf(reply, "6;%d;%dt", &height, &width) == 2 &&
            width > 0 && width <= 255 && height > 0 && height <= 255) {
            terminal->cell_width = width;
            terminal->cell_height = height;
        }
    } else if (final == 'c' && *reply == '?') {
        const char *part = reply + 1;
        while (*part != '\0') {
            char *end;
            unsigned long value = strtoul(part, &end, 10);
            if (end == part) {
                break;
            }
            if (value == 4) {
                terminal->sixel = 1;
            }
            if (*end != ';') {
                break;
            }
            part = end + 1;
        }
    }
}

static void consume_key(Terminal *terminal, KEY_EVENT_RECORD key)
{
    wchar_t ch = key.uChar.UnicodeChar;
    if (!key.bKeyDown || ch == L'\0') {
        return;
    }
    size_t length = terminal->reply_length;

    if (ch == 27) {
        if (key.wVirtualKeyCode == VK_ESCAPE) {
            terminal->quit = 1;
        } else {
            terminal->reply[0] = 27;
            terminal->reply_length = 1;
            terminal->escape_time = GetTickCount();
        }
        return;
    }

    if (length == 0) {
        if (ch == L'\r' || ch == L'\n' || ch == L'q' || ch == L'Q') {
            terminal->quit = 1;
        }
        return;
    }

    if ((length == 1 && ch != L'[') || ch > 127 ||
        length + 1 >= sizeof terminal->reply) {
        terminal->reply_length = 0;
        return;
    }

    terminal->reply[length++] = (char)ch;
    terminal->reply_length = length;
    if (length > 2 && ch >= L'@' && ch <= L'~') {
        parse_reply(terminal);
        terminal->reply_length = 0;
    }
}

static int read_input(Terminal *terminal)
{
    DWORD pending;
    if (!GetNumberOfConsoleInputEvents(terminal->input, &pending)) {
        return 0;
    }

    if (pending != 0) {
        INPUT_RECORD records[128];
        DWORD count;
        DWORD amount = pending < 128 ? pending : 128;
        if (!ReadConsoleInputW(terminal->input, records, amount, &count)) {
            return 0;
        }
        for (DWORD i = 0; i < count; ++i) {
            if (records[i].EventType == KEY_EVENT) {
                consume_key(terminal, records[i].Event.KeyEvent);
            }
        }
    }
    if (terminal->reply_length == 1 && GetTickCount() - terminal->escape_time > 75) {
        terminal->quit = 1;
    }
    if (InterlockedCompareExchange(&interrupted, 0, 0)) {
        terminal->quit = 1;
    }
    return 1;
}

static int initialize(Terminal *terminal)
{
    terminal->input = GetStdHandle(STD_INPUT_HANDLE);
    terminal->output = GetStdHandle(STD_OUTPUT_HANDLE);
    if (!GetConsoleMode(terminal->input, &terminal->input_mode) ||
        !GetConsoleMode(terminal->output, &terminal->output_mode)) {
        return 0;
    }
    DWORD input_flags = terminal->input_mode & ~(DWORD)(ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT);
    if (!SetConsoleMode(terminal->input, input_flags | ENABLE_VIRTUAL_TERMINAL_INPUT |
                        ENABLE_PROCESSED_INPUT)) {
        return 0;
    }
    if (!SetConsoleMode(terminal->output, terminal->output_mode |
                        ENABLE_VIRTUAL_TERMINAL_PROCESSING | ENABLE_PROCESSED_OUTPUT)) {
        SetConsoleMode(terminal->input, terminal->input_mode);
        return 0;
    }
    if (!SetConsoleCtrlHandler(on_interrupt, TRUE)) {
        SetConsoleMode(terminal->output, terminal->output_mode);
        SetConsoleMode(terminal->input, terminal->input_mode);
        return 0;
    }
    return 1;
}

static void restore(const Terminal *terminal)
{
    SetConsoleCtrlHandler(on_interrupt, FALSE);
    SetConsoleMode(terminal->output, terminal->output_mode);
    SetConsoleMode(terminal->input, terminal->input_mode);
}

static int query_graphics(Terminal *terminal)
{
    if (!send_text(terminal->output, "\x1b[c\x1b[16t")) {
        return 0;
    }
    DWORD started = GetTickCount();
    while (!terminal->quit && (!terminal->sixel || terminal->cell_width == 0) &&
           GetTickCount() - started < REPLY_TIMEOUT_MS) {
        if (!read_input(terminal)) {
            return 0;
        }
        Sleep(10);
    }
    return terminal->sixel && terminal->cell_width != 0;
}

typedef struct {
    ArtResolution resolution;
    Picture crop;
} Display;

static Display choose_picture(int width, int height)
{
    const ArtResolution resolutions[] = {HD_1080, HD_720};
    for (size_t i = 0; i < sizeof resolutions / sizeof *resolutions; ++i) {
        ArtResolution resolution = resolutions[i];
        ArtSize size = art_size(resolution);
        if (width >= size.width && height >= size.height) {
            return (Display){resolution, {0, 0, size.width, size.height}};
        }

        // Trim the surrounding matte when the full canvas needs more space.
        Picture card = {art_scale(177, size), art_top(size) + art_scale(30, size),
                        art_scale(846, size), art_scale(552, size)};
        int sixel_height = (card.height + 5) / 6 * 6;
        if (width >= card.width && height >= sixel_height) {
            return (Display){resolution, card};
        }
    }
    return (Display){0};
}

static int show_card(Terminal *terminal)
{
    CONSOLE_CURSOR_INFO cursor;
    BOOL was_hidden = GetConsoleCursorInfo(terminal->output, &cursor) && !cursor.bVisible;
    const char *clear = "\x1b[48;2;5;5;5m\x1b[2J\x1b[H";
    if (!send_text(terminal->output, "\x1b[?1049h\x1b[?25l\x1b[?80s\x1b[?80l")) {
        return 0;
    }

    int ok = 1;
    int last_width = 0;
    int last_height = 0;
    int last_cell_width = 0;
    int last_cell_height = 0;
    ArtResolution active = HD_720;
    HolidayArt *art = NULL;
    Sixel *encoder = NULL;
    DWORD started = GetTickCount();
    DWORD last_query = started;

    while (!terminal->quit && ok) {
        CONSOLE_SCREEN_BUFFER_INFO info;
        if (!read_input(terminal) || !GetConsoleScreenBufferInfo(terminal->output, &info)) {
            ok = 0;
            break;
        }
        if (terminal->quit) {
            break;
        }

        int columns = info.srWindow.Right - info.srWindow.Left + 1;
        int rows = info.srWindow.Bottom - info.srWindow.Top + 1;
        int width = columns * terminal->cell_width;
        int height = rows * terminal->cell_height;
        int resized = columns != last_width || rows != last_height ||
                      terminal->cell_width != last_cell_width ||
                      terminal->cell_height != last_cell_height;

        DWORD now = GetTickCount();
        if (now - last_query >= 1000) {
            ok = send_text(terminal->output, "\x1b[16t");
            last_query = now;
        }

        if (resized && ok) {
            ok = send_text(terminal->output, clear);
        }
        Display display = choose_picture(width, height);
        Picture crop = display.crop;
        if (crop.width == 0) {
            if (resized && ok) {
                ok = send_text(terminal->output,
                               "\x1b[38;2;131;234;102m"
                               "Maximize Windows Terminal to fit the card at its original size."
                               "\r\nEnter or Esc to exit.");
            }
        } else if (ok) {
            if (encoder == NULL || active != display.resolution) {
                active = display.resolution;
                free_sixel(encoder);
                free_art(art);
                art = load_art(active);
                encoder = art == NULL ? NULL : create_sixel(art, art_size(active));
                if (encoder == NULL) {
                    ok = 0;
                    break;
                }
                resized = 1;
            }
            const uint32_t *frame = art_frame(art, now - started);
            size_t length;
            const char *image = encode_sixel(encoder, frame, crop, resized, &length);
            if (length != 0) {
                char position[32];
                int left = (width - crop.width) / (2 * terminal->cell_width);
                int top = (height - crop.height) / (2 * terminal->cell_height);
                snprintf(position, sizeof position, "\x1b[%d;%dH", top + 1, left + 1);
                ok = send_text(terminal->output, position) &&
                     send_bytes(terminal->output, image, length);
            }
        }

        last_width = columns;
        last_height = rows;
        last_cell_width = terminal->cell_width;
        last_cell_height = terminal->cell_height;
        DWORD spent = GetTickCount() - now;
        if (spent < FRAME_MS) {
            Sleep(FRAME_MS - spent);
        }
    }

    free_sixel(encoder);
    free_art(art);
    send_text(terminal->output, "\x1b\\\x1b[?80r\x1b[0m\x1b[?1049l");
    send_text(terminal->output, was_hidden ? "\x1b[?25l" : "\x1b[?25h");
    return ok;
}

int main(void)
{
    Terminal terminal = {0};
    if (!initialize(&terminal)) {
        fputs("Run holiday.exe inside a Windows Terminal tab.\n", stderr);
        return 1;
    }

    int graphics = query_graphics(&terminal);
    if (!graphics || terminal.quit) {
        restore(&terminal);
        if (terminal.quit) {
            return 0;
        }
        fputs("The approved artwork requires Sixel graphics. Open Windows Terminal and run holiday.exe there.\n",
              stderr);
        return 1;
    }

    int ok = show_card(&terminal);
    restore(&terminal);
    if (!ok) {
        fputs("Could not display the holiday card in this terminal.\n", stderr);
    }
    return ok ? 0 : 1;
}
