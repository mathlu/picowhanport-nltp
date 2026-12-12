#include "han_json.h"

#include <string.h>

typedef struct {
    const char *obis;
    const char *key;
} obis_field_t;

/* Emitted in this order. */
static const obis_field_t FIELDS[] = {
    {"0-0:1.0.0", "timestamp"},
    {"1-0:1.8.0", "active_energy_out"},
    {"1-0:2.8.0", "active_energy_in"},
    {"1-0:3.8.0", "reactive_energy_out"},
    {"1-0:4.8.0", "reactive_energy_in"},
    {"1-0:1.7.0", "active_power_out"},
    {"1-0:2.7.0", "active_power_in"},
    {"1-0:3.7.0", "reactive_power_out"},
    {"1-0:4.7.0", "reactive_power_in"},
    {"1-0:21.7.0", "l1_active_power_out"},
    {"1-0:22.7.0", "l1_active_power_in"},
    {"1-0:41.7.0", "l2_active_power_out"},
    {"1-0:42.7.0", "l2_active_power_in"},
    {"1-0:61.7.0", "l3_active_power_out"},
    {"1-0:62.7.0", "l3_active_power_in"},
    {"1-0:23.7.0", "l1_reactive_power_out"},
    {"1-0:24.7.0", "l1_reactive_power_in"},
    {"1-0:43.7.0", "l2_reactive_power_out"},
    {"1-0:44.7.0", "l2_reactive_power_in"},
    {"1-0:63.7.0", "l3_reactive_power_out"},
    {"1-0:64.7.0", "l3_reactive_power_in"},
    {"1-0:32.7.0", "l1_voltage"},
    {"1-0:52.7.0", "l2_voltage"},
    {"1-0:72.7.0", "l3_voltage"},
    {"1-0:31.7.0", "l1_current"},
    {"1-0:51.7.0", "l2_current"},
    {"1-0:71.7.0", "l3_current"},
};

/* --- bounded JSON writer ------------------------------------------------ */

typedef struct {
    char *buf;
    size_t capacity;
    size_t length;
    bool ok;            /* cleared on the first write that does not fit; later writes are ignored */
} json_writer_t;

static void put_bytes(json_writer_t *w, const char *bytes, size_t n) {
    /* Always keep room for the NUL terminator. */
    if (!w->ok || n >= w->capacity - w->length) {
        w->ok = false;
        return;
    }
    memcpy(w->buf + w->length, bytes, n);
    w->length += n;
    w->buf[w->length] = '\0';
}

static void put_char(json_writer_t *w, char ch) {
    put_bytes(w, &ch, 1);
}

static void put_string(json_writer_t *w, const char *s, size_t n) {
    static const char HEX[] = "0123456789abcdef";

    put_char(w, '"');
    for (size_t i = 0; i < n; ++i) {
        unsigned char ch = (unsigned char)s[i];
        switch (ch) {
            case '"':  put_bytes(w, "\\\"", 2); break;
            case '\\': put_bytes(w, "\\\\", 2); break;
            case '\b': put_bytes(w, "\\b", 2); break;
            case '\f': put_bytes(w, "\\f", 2); break;
            case '\n': put_bytes(w, "\\n", 2); break;
            case '\r': put_bytes(w, "\\r", 2); break;
            case '\t': put_bytes(w, "\\t", 2); break;
            default:
                if (ch < 0x20) {
                    const char escape[6] = {'\\', 'u', '0', '0', HEX[ch >> 4], HEX[ch & 0xF]};
                    put_bytes(w, escape, sizeof(escape));
                } else {
                    put_char(w, (char)ch);
                }
                break;
        }
    }
    put_char(w, '"');
}

/* --- telegram parsing ---------------------------------------------------- */

typedef enum {
    OBIS_ABSENT,
    OBIS_FOUND,
    OBIS_MALFORMED,
} obis_lookup_t;

/*
 * Finds the first line of [text, end) that starts with "<obis>(" and returns its value: the text up to
 * the unit separator '*' or the closing ')'. Lines are separated by '\n'; a trailing '\r' is harmless
 * because the value always ends at ')'.
 */
static obis_lookup_t find_obis_value(const char *text, const char *end, const char *obis,
                                     const char **value, size_t *value_length) {
    size_t obis_length = strlen(obis);
    const char *line = text;

    while (line < end) {
        const char *line_end = memchr(line, '\n', (size_t)(end - line));
        if (!line_end) {
            line_end = end;
        }

        if ((size_t)(line_end - line) > obis_length &&
            memcmp(line, obis, obis_length) == 0 && line[obis_length] == '(') {
            const char *start = line + obis_length + 1;
            const char *close = memchr(start, ')', (size_t)(line_end - start));
            if (!close) {
                return OBIS_ABSENT;
            }
            const char *stop = memchr(start, '*', (size_t)(close - start));
            if (!stop) {
                stop = close;
            }
            if (memchr(start, '(', (size_t)(stop - start))) {
                return OBIS_MALFORMED;
            }
            if (stop == start) {
                return OBIS_ABSENT;
            }
            *value = start;
            *value_length = (size_t)(stop - start);
            return OBIS_FOUND;
        }

        if (line_end == end) {
            break;
        }
        line = line_end + 1;
    }
    return OBIS_ABSENT;
}

/*
 * Finds the identification line: the first line starting with '/' (the telegram buffer may begin with
 * the previous telegram's CRC, so it is not necessarily the first line). Returns its text after the
 * '/', without the line ending; false if there is none or it is empty.
 */
static bool find_header(const char *text, const char *end, const char **header, size_t *header_length) {
    const char *line = text;

    while (line < end) {
        const char *line_end = memchr(line, '\n', (size_t)(end - line));
        if (!line_end) {
            line_end = end;
        }

        if (*line == '/') {
            const char *stop = line_end;
            if (stop > line && stop[-1] == '\r') {
                --stop;
            }
            *header = line + 1;
            *header_length = (size_t)(stop - *header);
            return *header_length > 0;
        }

        if (line_end == end) {
            break;
        }
        line = line_end + 1;
    }
    return false;
}

/*
 * The installation identifier in a header of the form "XXXZ\Ident" (XXX = manufacturer, Z = baud rate
 * character). Many meters send only "XXXZ<model>", which identifies no installation.
 */
static bool header_ident(const char *header, size_t header_length,
                         const char **ident, size_t *ident_length) {
    static const size_t PREFIX_LENGTH = 5;  /* "XXXZ\" */
    if (header_length <= PREFIX_LENGTH || header[PREFIX_LENGTH - 1] != '\\') {
        return false;
    }
    *ident = header + PREFIX_LENGTH;
    *ident_length = header_length - PREFIX_LENGTH;
    return true;
}

static void put_member(json_writer_t *w, bool *first, const char *key,
                       const char *value, size_t value_length) {
    if (!*first) {
        put_char(w, ',');
    }
    put_string(w, key, strlen(key));
    put_char(w, ':');
    put_string(w, value, value_length);
    *first = false;
}

bool han_telegram_to_json(const char *telegram, const han_json_options_t *options,
                          char *output, size_t capacity, size_t *output_length) {
    static const han_json_options_t DEFAULTS = {NULL, NULL, false};
    if (!options) {
        options = &DEFAULTS;
    }
    if (capacity == 0) {
        return false;
    }

    const char *end = telegram + strlen(telegram);
    json_writer_t w = {output, capacity, 0, true};
    bool first = true;

    put_char(&w, '{');

    const char *header = NULL;
    size_t header_length = 0;
    bool have_header = find_header(telegram, end, &header, &header_length);

    const char *ident;
    size_t ident_length;
    if (options->node_id) {
        put_member(&w, &first, "node_id", options->node_id, strlen(options->node_id));
    } else if (have_header && header_ident(header, header_length, &ident, &ident_length)) {
        put_member(&w, &first, "node_id", ident, ident_length);
    } else if (options->fallback_node_id) {
        put_member(&w, &first, "node_id", options->fallback_node_id, strlen(options->fallback_node_id));
    }
    if (have_header) {
        put_member(&w, &first, "meter", header, header_length);
    }

    for (size_t i = 0; i < sizeof(FIELDS) / sizeof(FIELDS[0]); ++i) {
        const char *value;
        size_t value_length;

        obis_lookup_t found = find_obis_value(telegram, end, FIELDS[i].obis, &value, &value_length);
        if (found == OBIS_MALFORMED) {
            return false;
        }
        if (found == OBIS_ABSENT) {
            continue;
        }

        put_member(&w, &first, FIELDS[i].key, value, value_length);
    }
    if (options->include_raw) {
        put_member(&w, &first, "raw_telegram", telegram, (size_t)(end - telegram));
    }
    put_char(&w, '}');

    if (!w.ok) {
        return false;
    }
    if (output_length) {
        *output_length = w.length;
    }
    return true;
}
