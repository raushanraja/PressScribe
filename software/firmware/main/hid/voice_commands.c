#include "voice_commands.h"

#include "hid_keycodes.h"

#include <string.h>
#include <strings.h>

#include "esp_log.h"

static const char *TAG = "voice_cmd";

typedef struct {
    const char *word;
    uint8_t keycode;
} key_cmd_t;

typedef struct {
    const char *word;
    uint8_t modifier;
} mod_cmd_t;

typedef struct {
    const char *name;
    const char *url;
} url_cmd_t;

static os_type_t s_os = OS_LINUX;

static const key_cmd_t s_key_cmds[] = {
    {"enter", HID_KEY_ENTER},
    {"return", HID_KEY_ENTER},
    {"escape", HID_KEY_ESCAPE},
    {"esc", HID_KEY_ESCAPE},
    {"backspace", HID_KEY_BACKSPACE},
    {"tab", HID_KEY_TAB},
    {"space", HID_KEY_SPACE},
    {"delete", HID_KEY_DELETE},
    {"home", HID_KEY_HOME},
    {"end", HID_KEY_END},
    {"pageup", HID_KEY_PAGE_UP},
    {"pagedown", HID_KEY_PAGE_DOWN},
    {"right", HID_KEY_RIGHT},
    {"left", HID_KEY_LEFT},
    {"down", HID_KEY_DOWN},
    {"up", HID_KEY_UP},
};

static const key_cmd_t s_phrase_cmds[] = {
    {"next line", HID_KEY_ENTER},
    {"new line", HID_KEY_ENTER},
    {"page up", HID_KEY_PAGE_UP},
    {"page down", HID_KEY_PAGE_DOWN},
};

static const mod_cmd_t s_mod_cmds[] = {
    {"control", HID_MOD_LEFT_CTRL},
    {"ctrl", HID_MOD_LEFT_CTRL},
    {"alt", HID_MOD_LEFT_ALT},
    {"command", HID_MOD_LEFT_GUI},
    {"cmd", HID_MOD_LEFT_GUI},
    {"shift", HID_MOD_LEFT_SHIFT},
};

static const url_cmd_t s_url_cmds[] = {
    {"chat", "https://chat.google.com"},
    {"gmail", "https://mail.google.com"},
    {"mail", "https://mail.google.com"},
    {"calendar", "https://calendar.google.com"},
    {"meet", "https://meet.google.com"},
    {"google meet", "https://meet.google.com"},
    {"meetings", "https://meet.google.com"},
    {"drive", "https://drive.google.com"},
    {"docs", "https://docs.google.com"},
    {"sheets", "https://sheets.google.com"},
    {"slides", "https://slides.google.com"},
    {"maps", "https://maps.google.com"},
    {"youtube", "https://youtube.com"},
    {"github", "https://github.com"},
    {"jira", "https://jira.atlassian.com"},
    {"confluence", "https://confluence.atlassian.com"},
    {"bitbucket", "https://bitbucket.org"},
    {"trello", "https://trello.com"},
    {"slack", "https://slack.com"},
    {"notion", "https://notion.so"},
    {"figma", "https://figma.com"},
    {"reddit", "https://reddit.com"},
    {"twitter", "https://x.com"},
};

static const char *s_os_change_prefixes[] = {
    "change operating system to ",
    "change os to ",
    "change to ",
    "switch operating system to ",
    "switch os to ",
    "switch to ",
    "set os to ",
};

void voice_commands_set_os(os_type_t os) {
    s_os = os;
}

/* Copies text into buf stripping trailing punctuation/space and leading
 * space — the canonical form for command matching. Returns the stripped
 * string (buf), or NULL when nothing meaningful remains. */
static const char *trim_command(const char *text, char *buf, size_t cap) {
    size_t len = strlen(text);
    while (len > 0 && (text[len - 1] == ' ' || text[len - 1] == '.' ||
                       text[len - 1] == '!' || text[len - 1] == '?')) {
        --len;
    }
    while (len > 0 && text[0] == ' ') {
        ++text;
        --len;
    }
    if (len == 0 || len >= cap) {
        return NULL;
    }
    memcpy(buf, text, len);
    buf[len] = '\0';
    return buf;
}

static int find_key_cmd(const char *word, uint8_t *keycode) {
    for (size_t i = 0; i < sizeof s_key_cmds / sizeof s_key_cmds[0]; ++i) {
        if (strcasecmp(word, s_key_cmds[i].word) == 0) {
            *keycode = s_key_cmds[i].keycode;
            return 0;
        }
    }
    return -1;
}

static int find_phrase_cmd(const char *phrase, uint8_t *keycode) {
    for (size_t i = 0; i < sizeof s_phrase_cmds / sizeof s_phrase_cmds[0];
         ++i) {
        if (strcasecmp(phrase, s_phrase_cmds[i].word) == 0) {
            *keycode = s_phrase_cmds[i].keycode;
            return 0;
        }
    }
    return -1;
}

static int find_mod_cmd(const char *word, uint8_t *modifier) {
    for (size_t i = 0; i < sizeof s_mod_cmds / sizeof s_mod_cmds[0]; ++i) {
        if (strcasecmp(word, s_mod_cmds[i].word) == 0) {
            *modifier = s_mod_cmds[i].modifier;
            return 0;
        }
    }
    return -1;
}

static const char *strip_prefix(const char *s) {
    static const char *prefixes[] = {"press ", "go to ", "go "};
    for (size_t i = 0; i < sizeof prefixes / sizeof prefixes[0]; ++i) {
        size_t plen = strlen(prefixes[i]);
        if (strncasecmp(s, prefixes[i], plen) == 0) {
            return s + plen;
        }
    }
    return s;
}

static void emit_pause(vc_emit_fn emit, void *ctx) {
    hid_key_t pause = {.modifier = HID_MOD_PAUSE, .keycode = HID_KEY_PAUSE};
    emit(pause, ctx);
}

int voice_commands_extract_os_change(const char *text, os_type_t *os) {
    if (text == NULL || os == NULL) {
        return 0;
    }
    char buf[64];
    const char *cmd = trim_command(text, buf, sizeof buf);
    if (cmd == NULL) {
        return 0;
    }
    for (size_t i = 0; i < sizeof s_os_change_prefixes / sizeof s_os_change_prefixes[0];
         ++i) {
        size_t plen = strlen(s_os_change_prefixes[i]);
        if (strncasecmp(cmd, s_os_change_prefixes[i], plen) != 0) {
            continue;
        }
        const char *target = cmd + plen;
        if (target[0] != '\0' && app_config_parse_os(target, os) == 0) {
            return 1;
        }
        return 0;
    }
    return 0;
}

static int try_open_command(const char *cmd, vc_emit_fn emit, void *ctx);

static int try_sequence_command(const char *cmd, vc_emit_fn emit, void *ctx) {
    if (strcasecmp(cmd, "clear input") != 0 &&
        strcasecmp(cmd, "clear all") != 0 &&
        strcasecmp(cmd, "clear text") != 0) {
        return -1;
    }
    ESP_LOGI(TAG, "sequence command: '%s' → Ctrl+A, Backspace", cmd);
    hid_key_t select_all = {.modifier = HID_MOD_LEFT_CTRL, .keycode = HID_KEY_A};
    emit(select_all, ctx);
    hid_key_t backspace = {.modifier = 0, .keycode = HID_KEY_BACKSPACE};
    emit(backspace, ctx);
    return 1;
}

static int try_open_command(const char *cmd, vc_emit_fn emit, void *ctx) {
    if (strncasecmp(cmd, "open ", 5) != 0) {
        return -1;
    }
    const char *app = cmd + 5;
    while (*app == ' ') {
        ++app;
    }
    if (*app == '\0') {
        return -1;
    }

    const char *url = NULL;
    for (size_t i = 0; i < sizeof s_url_cmds / sizeof s_url_cmds[0]; ++i) {
        if (strcasecmp(app, s_url_cmds[i].name) == 0) {
            url = s_url_cmds[i].url;
            break;
        }
    }
    if (url == NULL) {
        return -1;
    }

    hid_key_t launcher;
    switch (s_os) {
    case OS_WINDOWS:
        launcher =
            (hid_key_t){.modifier = HID_MOD_LEFT_GUI, .keycode = HID_KEY_R};
        break;
    case OS_MACOS:
        launcher = (hid_key_t){.modifier = HID_MOD_LEFT_GUI,
                               .keycode = HID_KEY_SPACE};
        break;
    default:
        launcher =
            (hid_key_t){.modifier = HID_MOD_LEFT_ALT, .keycode = HID_KEY_F2};
        break;
    }

    emit(launcher, ctx);
    emit_pause(emit, ctx);
    ESP_LOGI(TAG, "open '%s' → %s (os=%d)", app, url, (int)s_os);
    hid_keymap_type_ascii(url, (hid_emit_fn)emit, ctx);
    hid_key_t enter = {.modifier = 0, .keycode = HID_KEY_ENTER};
    emit(enter, ctx);
    return 1;
}

static int try_command(const char *text, vc_emit_fn emit, void *ctx) {
    char buf[128];
    const char *cmd = trim_command(text, buf, sizeof buf);
    if (cmd == NULL) {
        return -1;
    }
    cmd = strip_prefix(cmd);
    while (*cmd == ' ') {
        ++cmd;
    }
    if (*cmd == '\0') {
        return -1;
    }

    int r = try_sequence_command(cmd, emit, ctx);
    if (r >= 0) {
        return r;
    }

    r = try_open_command(cmd, emit, ctx);
    if (r >= 0) {
        return r;
    }

    uint8_t phrase_key;
    if (find_phrase_cmd(cmd, &phrase_key) == 0) {
        ESP_LOGI(TAG, "phrase command: '%s' → keycode 0x%02X", cmd,
                 phrase_key);
        hid_key_t key = {.modifier = 0, .keycode = phrase_key};
        emit(key, ctx);
        return 1;
    }

    char *sp = strchr(cmd, ' ');
    if (sp == NULL) {
        uint8_t keycode;
        if (find_key_cmd(cmd, &keycode) == 0) {
            ESP_LOGI(TAG, "key command: '%s' → keycode 0x%02X", cmd,
                     keycode);
            hid_key_t key = {.modifier = 0, .keycode = keycode};
            emit(key, ctx);
            return 1;
        }
        return -1;
    }

    *sp = '\0';
    const char *w1 = cmd;
    const char *w2 = sp + 1;
    while (*w2 == ' ') {
        ++w2;
    }
    if (strchr(w2, ' ') != NULL) {
        return -1;
    }

    uint8_t modifier, keycode;
    if (find_mod_cmd(w1, &modifier) == 0 && find_key_cmd(w2, &keycode) == 0) {
        ESP_LOGI(TAG, "combo command: '%s+%s' → mod 0x%02X key 0x%02X", w1,
                 w2, modifier, keycode);
        hid_key_t key = {.modifier = modifier, .keycode = keycode};
        emit(key, ctx);
        return 1;
    }
    return -1;
}

int voice_commands_type(const char *text, vc_emit_fn emit, void *ctx) {
    if (text == NULL || emit == NULL) {
        return -1;
    }

    int n = try_command(text, emit, ctx);
    if (n >= 0) {
        return n;
    }

    return hid_keymap_type_ascii(text, (hid_emit_fn)emit, ctx);
}
