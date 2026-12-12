#include "han_json.h"
#include "han_sample_telegram.h"
#include "test_util.h"

/* As received from a Landis+Gyr E360, including the previous telegram's CRC in front. */
#define LG_E360_TELEGRAM \
    "0917\r\n" \
    "/LGF5E360\r\n" \
    "\r\n" \
    "0-0:1.0.0(261212113830W)\r\n" \
    "1-0:1.8.0(00011343.003*kWh)\r\n" \
    "1-0:2.8.0(00000000.056*kWh)\r\n" \
    "1-0:3.8.0(00000808.507*kVArh)\r\n" \
    "1-0:4.8.0(00001290.678*kVArh)\r\n" \
    "1-0:1.7.0(0002.720*kW)\r\n" \
    "1-0:2.7.0(0000.000*kW)\r\n" \
    "1-0:3.7.0(0000.346*kVAr)\r\n" \
    "1-0:4.7.0(0000.000*kVAr)\r\n" \
    "1-0:21.7.0(0000.596*kW)\r\n" \
    "1-0:22.7.0(0000.000*kW)\r\n" \
    "1-0:41.7.0(0002.111*kW)\r\n" \
    "1-0:42.7.0(0000.000*kW)\r\n" \
    "1-0:61.7.0(0000.012*kW)\r\n" \
    "1-0:62.7.0(0000.000*kW)\r\n" \
    "1-0:23.7.0(0000.000*kVAr)\r\n" \
    "1-0:24.7.0(0000.148*kVAr)\r\n" \
    "1-0:43.7.0(0000.514*kVAr)\r\n" \
    "1-0:44.7.0(0000.000*kVAr)\r\n" \
    "1-0:63.7.0(0000.000*kVAr)\r\n" \
    "1-0:64.7.0(0000.019*kVAr)\r\n" \
    "1-0:32.7.0(225.6*V)\r\n" \
    "1-0:52.7.0(227.0*V)\r\n" \
    "1-0:72.7.0(230.3*V)\r\n" \
    "1-0:31.7.0(002.7*A)\r\n" \
    "1-0:51.7.0(009.5*A)\r\n" \
    "1-0:71.7.0(000.0*A)\r\n" \
    "!"

static char out[4096];

/* Converts `telegram` with `options` and a large buffer; returns the JSON or "<failed>". */
static const char *to_json_opts(const char *telegram, const han_json_options_t *options) {
    size_t len = 0;
    if (!han_telegram_to_json(telegram, options, out, sizeof(out), &len)) {
        return "<failed>";
    }
    CHECK(len == strlen(out));
    return out;
}

static const char *to_json(const char *telegram) {
    return to_json_opts(telegram, NULL);
}

/* --- readings ----------------------------------------------------------- */

static void sample_telegram_converts_all_fields_in_table_order(void) {
    CHECK_STR_EQ(to_json(HAN_SAMPLE_TELEGRAM),
        "{\"node_id\":\"253833635_A\","
        "\"meter\":\"ELL5\\\\253833635_A\","
        "\"timestamp\":\"210217184019W\","
        "\"active_energy_out\":\"00006678.394\","
        "\"active_energy_in\":\"00000000.000\","
        "\"reactive_energy_out\":\"00000021.988\","
        "\"reactive_energy_in\":\"00001020.971\","
        "\"active_power_out\":\"0001.727\","
        "\"active_power_in\":\"0000.000\","
        "\"reactive_power_out\":\"0000.000\","
        "\"reactive_power_in\":\"0000.309\","
        "\"l1_active_power_out\":\"0001.023\","
        "\"l1_active_power_in\":\"0000.000\","
        "\"l2_active_power_out\":\"0000.350\","
        "\"l2_active_power_in\":\"0000.000\","
        "\"l3_active_power_out\":\"0000.353\","
        "\"l3_active_power_in\":\"0000.000\","
        "\"l1_reactive_power_out\":\"0000.000\","
        "\"l1_reactive_power_in\":\"0000.009\","
        "\"l2_reactive_power_out\":\"0000.000\","
        "\"l2_reactive_power_in\":\"0000.161\","
        "\"l3_reactive_power_out\":\"0000.000\","
        "\"l3_reactive_power_in\":\"0000.138\","
        "\"l1_voltage\":\"240.3\","
        "\"l2_voltage\":\"240.1\","
        "\"l3_voltage\":\"241.3\","
        "\"l1_current\":\"004.2\","
        "\"l2_current\":\"001.6\","
        "\"l3_current\":\"001.7\"}");
}

static void landis_gyr_e360_telegram(void) {
    han_json_options_t options = {.fallback_node_id = "E6614103E7452D2F"};
    CHECK_STR_EQ(to_json_opts(LG_E360_TELEGRAM, &options),
        "{\"node_id\":\"E6614103E7452D2F\","
        "\"meter\":\"LGF5E360\","
        "\"timestamp\":\"261212113830W\","
        "\"active_energy_out\":\"00011343.003\","
        "\"active_energy_in\":\"00000000.056\","
        "\"reactive_energy_out\":\"00000808.507\","
        "\"reactive_energy_in\":\"00001290.678\","
        "\"active_power_out\":\"0002.720\","
        "\"active_power_in\":\"0000.000\","
        "\"reactive_power_out\":\"0000.346\","
        "\"reactive_power_in\":\"0000.000\","
        "\"l1_active_power_out\":\"0000.596\","
        "\"l1_active_power_in\":\"0000.000\","
        "\"l2_active_power_out\":\"0002.111\","
        "\"l2_active_power_in\":\"0000.000\","
        "\"l3_active_power_out\":\"0000.012\","
        "\"l3_active_power_in\":\"0000.000\","
        "\"l1_reactive_power_out\":\"0000.000\","
        "\"l1_reactive_power_in\":\"0000.148\","
        "\"l2_reactive_power_out\":\"0000.514\","
        "\"l2_reactive_power_in\":\"0000.000\","
        "\"l3_reactive_power_out\":\"0000.000\","
        "\"l3_reactive_power_in\":\"0000.019\","
        "\"l1_voltage\":\"225.6\","
        "\"l2_voltage\":\"227.0\","
        "\"l3_voltage\":\"230.3\","
        "\"l1_current\":\"002.7\","
        "\"l2_current\":\"009.5\","
        "\"l3_current\":\"000.0\"}");
}

static void empty_telegram_gives_empty_object(void) {
    CHECK_STR_EQ(to_json(""), "{}");
    CHECK_STR_EQ(to_json("\r\n!"), "{}");
}

static void unknown_codes_are_ignored(void) {
    CHECK_STR_EQ(to_json("1-0:99.9.9(123*X)\r\n1-0:32.7.0(230.0*V)\r\n!"),
                 "{\"l1_voltage\":\"230.0\"}");
}

static void codes_must_match_exactly_at_line_start(void) {
    /* "1-0:1.7.0" must not match "1-0:1.7.01" or a code in the middle of a line. */
    CHECK_STR_EQ(to_json("1-0:1.7.01(5*kW)\r\nx1-0:1.7.0(6*kW)\r\n"), "{}");
    /* "1-0:21.7.0" contains "1-0:1.7.0"-like text but is a different code. */
    CHECK_STR_EQ(to_json("1-0:21.7.0(7*kW)\r\n"), "{\"l1_active_power_out\":\"7\"}");
}

static void output_order_follows_table_not_telegram(void) {
    CHECK_STR_EQ(to_json("1-0:32.7.0(230*V)\r\n0-0:1.0.0(ts)\r\n"),
                 "{\"timestamp\":\"ts\",\"l1_voltage\":\"230\"}");
}

static void value_without_unit_is_kept_whole(void) {
    CHECK_STR_EQ(to_json("0-0:1.0.0(210217184019W)\r\n"), "{\"timestamp\":\"210217184019W\"}");
}

static void empty_or_unterminated_values_are_omitted(void) {
    CHECK_STR_EQ(to_json("1-0:1.8.0()\r\n"), "{}");
    CHECK_STR_EQ(to_json("1-0:1.8.0(*kWh)\r\n"), "{}");
    CHECK_STR_EQ(to_json("1-0:1.8.0(123*kWh\r\n"), "{}");
    /* ')' on a later line does not close the value. */
    CHECK_STR_EQ(to_json("1-0:1.8.0(123\r\n)\r\n"), "{}");
}

static void first_occurrence_wins(void) {
    CHECK_STR_EQ(to_json("1-0:32.7.0(1*V)\r\n1-0:32.7.0(2*V)\r\n"), "{\"l1_voltage\":\"1\"}");
    /* Even when the first occurrence is unusable. */
    CHECK_STR_EQ(to_json("1-0:32.7.0()\r\n1-0:32.7.0(2*V)\r\n"), "{}");
}

static void open_paren_in_value_is_an_error(void) {
    CHECK(!han_telegram_to_json("1-0:32.7.0(2(3)*V)\r\n", NULL, out, sizeof(out), NULL));
    /* ...but only inside the value, not in the unit. */
    CHECK_STR_EQ(to_json("1-0:32.7.0(2*V(\r\n)"), "{}");
    CHECK_STR_EQ(to_json("1-0:32.7.0(2*(V)\r\n"), "{\"l1_voltage\":\"2\"}");
}

static void handles_lf_only_and_missing_final_newline(void) {
    CHECK_STR_EQ(to_json("1-0:31.7.0(1*A)\n1-0:51.7.0(2*A)"),
                 "{\"l1_current\":\"1\",\"l2_current\":\"2\"}");
}

static void special_characters_are_escaped(void) {
    CHECK_STR_EQ(to_json("0-0:1.0.0(a\"b\\c\td\x01\x1f\b\f\r)\n"),
                 "{\"timestamp\":\"a\\\"b\\\\c\\td\\u0001\\u001f\\b\\f\\r\"}");
}

/* --- capacity ------------------------------------------------------------- */

static void respects_output_capacity(void) {
    const char *telegram = "1-0:32.7.0(230*V)\r\n";
    const char *expected = "{\"l1_voltage\":\"230\"}";
    size_t need = strlen(expected) + 1;
    size_t len = 0;

    CHECK(han_telegram_to_json(telegram, NULL, out, need, &len));
    CHECK(len == need - 1);
    CHECK_STR_EQ(out, expected);

    for (size_t cap = 0; cap < need; ++cap) {
        memset(out, 'X', sizeof(out));
        CHECK(!han_telegram_to_json(telegram, NULL, out, cap, &len));
        CHECK(out[cap] == 'X'); /* never writes past capacity */
    }

    CHECK(!han_telegram_to_json("", NULL, out, 2, NULL));
    CHECK(han_telegram_to_json("", NULL, out, 3, NULL));
    CHECK_STR_EQ(out, "{}");
}

static void escaping_counts_toward_capacity(void) {
    /* {"timestamp":"\""} is 18 chars plus NUL: the escaped quote takes two. */
    CHECK(!han_telegram_to_json("0-0:1.0.0(\")\n", NULL, out, 18, NULL));
    CHECK(han_telegram_to_json("0-0:1.0.0(\")\n", NULL, out, 19, NULL));
    CHECK_STR_EQ(out, "{\"timestamp\":\"\\\"\"}");
}

/* --- header: meter and node_id -------------------------------------------- */

static void header_becomes_meter(void) {
    CHECK_STR_EQ(to_json("/LGF5E360\r\n\r\n1-0:32.7.0(230*V)\r\n!"),
                 "{\"meter\":\"LGF5E360\",\"l1_voltage\":\"230\"}");
    /* LF-only line ends work too. */
    CHECK_STR_EQ(to_json("/KFM5KAIFA-METER\n!"), "{\"meter\":\"KFM5KAIFA-METER\"}");
}

static void header_after_previous_crc(void) {
    /* The framer puts the previous telegram's CRC in front of the header line. */
    CHECK_STR_EQ(to_json("1A2B\r\n/LGF5E360\r\n\r\n!"), "{\"meter\":\"LGF5E360\"}");
}

static void header_must_start_a_line(void) {
    CHECK_STR_EQ(to_json("x/LGF5E360\r\n!"), "{}");
}

static void empty_header_is_omitted(void) {
    CHECK_STR_EQ(to_json("/\r\n!"), "{}");
    CHECK_STR_EQ(to_json("/"), "{}");
}

static void only_first_header_line_counts(void) {
    CHECK_STR_EQ(to_json("/AAA1\\first\r\n/BBB2\\second\r\n!"),
                 "{\"node_id\":\"first\",\"meter\":\"AAA1\\\\first\"}");
    /* A first header without an ident is not replaced by a later one. */
    CHECK_STR_EQ(to_json("/bad\r\n/BBB2\\second\r\n!"), "{\"meter\":\"bad\"}");
}

static void header_ident_becomes_node_id(void) {
    CHECK_STR_EQ(to_json("/ELL5\\253833635_A\r\n!"),
                 "{\"node_id\":\"253833635_A\",\"meter\":\"ELL5\\\\253833635_A\"}");
}

static void header_without_ident_gives_no_node_id(void) {
    CHECK_STR_EQ(to_json("/ELL5253833635_A\r\n!"), "{\"meter\":\"ELL5253833635_A\"}");  /* no '\' */
    CHECK_STR_EQ(to_json("/EL5\\2538\r\n!"), "{\"meter\":\"EL5\\\\2538\"}");          /* '\' misplaced */
    CHECK_STR_EQ(to_json("/ELL5\\\r\n!"), "{\"meter\":\"ELL5\\\\\"}");                 /* empty ident */
}

static void configured_node_id_wins(void) {
    han_json_options_t options = {.node_id = "home", .fallback_node_id = "BOARD"};
    CHECK_STR_EQ(to_json_opts("/ELL5\\253833635_A\r\n!", &options),
                 "{\"node_id\":\"home\",\"meter\":\"ELL5\\\\253833635_A\"}");
    CHECK_STR_EQ(to_json_opts("1-0:32.7.0(230*V)\r\n!", &options),
                 "{\"node_id\":\"home\",\"l1_voltage\":\"230\"}");
}

static void header_ident_beats_fallback(void) {
    han_json_options_t options = {.fallback_node_id = "BOARD"};
    CHECK_STR_EQ(to_json_opts("/ELL5\\253833635_A\r\n!", &options),
                 "{\"node_id\":\"253833635_A\",\"meter\":\"ELL5\\\\253833635_A\"}");
}

static void fallback_used_without_header(void) {
    han_json_options_t options = {.fallback_node_id = "BOARD"};
    CHECK_STR_EQ(to_json_opts("1-0:32.7.0(230*V)\r\n!", &options),
                 "{\"node_id\":\"BOARD\",\"l1_voltage\":\"230\"}");
}

static void node_id_and_meter_are_escaped(void) {
    han_json_options_t options = {.node_id = "a\"b"};
    CHECK_STR_EQ(to_json_opts("/X\"Y\r\n!", &options),
                 "{\"node_id\":\"a\\\"b\",\"meter\":\"X\\\"Y\"}");
}

/* --- raw telegram ------------------------------------------------------------ */

static void raw_telegram_is_appended_escaped(void) {
    han_json_options_t options = {.include_raw = true};
    CHECK_STR_EQ(to_json_opts("1A2B\r\n/LGF5E360\r\n1-0:32.7.0(230*V)\r\n!", &options),
        "{\"meter\":\"LGF5E360\",\"l1_voltage\":\"230\","
        "\"raw_telegram\":\"1A2B\\r\\n/LGF5E360\\r\\n1-0:32.7.0(230*V)\\r\\n!\"}");
}

static void raw_telegram_alone_when_nothing_is_recognised(void) {
    han_json_options_t options = {.include_raw = true};
    CHECK_STR_EQ(to_json_opts("hello!", &options), "{\"raw_telegram\":\"hello!\"}");
}

static void real_telegram_with_raw_fits_firmware_buffer(void) {
    char buf[4096];     /* JSON_MAX_LEN in main.c */
    han_json_options_t options = {.fallback_node_id = "E6614103E7452D2F", .include_raw = true};
    size_t len = 0;
    CHECK(han_telegram_to_json(LG_E360_TELEGRAM, &options, buf, sizeof(buf), &len));
    CHECK(han_telegram_to_json(HAN_SAMPLE_TELEGRAM, &options, buf, sizeof(buf), &len));
}

static void raw_counts_toward_capacity(void) {
    han_json_options_t options = {.include_raw = true};
    const char *expected = "{\"raw_telegram\":\"a\\r\\n!\"}";
    size_t need = strlen(expected) + 1;
    CHECK(!han_telegram_to_json("a\r\n!", &options, out, need - 1, NULL));
    CHECK(han_telegram_to_json("a\r\n!", &options, out, need, NULL));
    CHECK_STR_EQ(out, expected);
}

int main(void) {
    printf("han_json\n");
    RUN_TEST(sample_telegram_converts_all_fields_in_table_order);
    RUN_TEST(landis_gyr_e360_telegram);
    RUN_TEST(empty_telegram_gives_empty_object);
    RUN_TEST(unknown_codes_are_ignored);
    RUN_TEST(codes_must_match_exactly_at_line_start);
    RUN_TEST(output_order_follows_table_not_telegram);
    RUN_TEST(value_without_unit_is_kept_whole);
    RUN_TEST(empty_or_unterminated_values_are_omitted);
    RUN_TEST(first_occurrence_wins);
    RUN_TEST(open_paren_in_value_is_an_error);
    RUN_TEST(handles_lf_only_and_missing_final_newline);
    RUN_TEST(special_characters_are_escaped);
    RUN_TEST(respects_output_capacity);
    RUN_TEST(escaping_counts_toward_capacity);
    RUN_TEST(header_becomes_meter);
    RUN_TEST(header_after_previous_crc);
    RUN_TEST(header_must_start_a_line);
    RUN_TEST(empty_header_is_omitted);
    RUN_TEST(only_first_header_line_counts);
    RUN_TEST(header_ident_becomes_node_id);
    RUN_TEST(header_without_ident_gives_no_node_id);
    RUN_TEST(configured_node_id_wins);
    RUN_TEST(header_ident_beats_fallback);
    RUN_TEST(fallback_used_without_header);
    RUN_TEST(node_id_and_meter_are_escaped);
    RUN_TEST(raw_telegram_is_appended_escaped);
    RUN_TEST(raw_telegram_alone_when_nothing_is_recognised);
    RUN_TEST(real_telegram_with_raw_fits_firmware_buffer);
    RUN_TEST(raw_counts_toward_capacity);
    return TEST_RESULT();
}
