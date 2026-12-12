#ifndef HAN_JSON_H
#define HAN_JSON_H

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    /* "node_id": this if set; otherwise the Ident of a "/XXXZ\Ident" header line; otherwise
       fallback_node_id; omitted if none of them is available. */
    const char *node_id;
    const char *fallback_node_id;
    /* Append the whole telegram as "raw_telegram", for diagnosing what a meter sends. Escaping makes
       it larger than the telegram itself (each CR LF becomes 4 characters). */
    bool include_raw;
} han_json_options_t;

/*
 * Converts a HAN port telegram (IEC 62056-21 style "OBIS(value*unit)" lines) into a flat JSON object:
 *
 *   "node_id"        see han_json_options_t
 *   "meter"          the identification line without its '/', e.g. "LGF5E360"; omitted if missing
 *   readings         the OBIS codes this module knows, as strings in a fixed key order, unit stripped
 *                    ("1-0:32.7.0(240.3*V)" becomes "l1_voltage":"240.3"). The first line for a code
 *                    wins; codes that are missing, empty or have no closing ')' are omitted.
 *   "raw_telegram"   if options->include_raw
 *
 * `options` may be NULL: no configured node ID, no raw telegram.
 *
 * Returns false if a value contains '(' (malformed telegram) or the JSON plus its NUL terminator does
 * not fit in `capacity` bytes. On success `output` is NUL-terminated and, if `output_length` is not
 * NULL, it receives the JSON length without the terminator.
 */
bool han_telegram_to_json(const char *telegram, const han_json_options_t *options,
                          char *output, size_t capacity, size_t *output_length);

#endif
