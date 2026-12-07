#include "test_common.h"

/* Forward declarations for the per-module suites aggregated below. */

/* test_window.c */
void test_create_main_window_calls_gtk_window_new(void **state);
void test_create_main_window_title_is_siters(void **state);
void test_create_main_window_sets_correct_size(void **state);
void test_create_main_window_connects_destroy_signal(void **state);
void test_create_main_window_returns_valid_pointer(void **state);
void test_create_main_window_initialization_sequence(void **state);

/* test_links.c */
void test_has_link_at_inside_rectangle(void **state);
void test_has_link_at_outside_rectangle(void **state);
void test_has_link_at_null_safety(void **state);
void test_is_safe_link_scheme_safe(void **state);
void test_is_safe_link_scheme_unsafe(void **state);
void test_is_safe_link_scheme_malformed(void **state);

/* test_view.c */
void test_widget_to_page_coords_inside_page(void **state);
void test_widget_to_page_coords_outside_page(void **state);
void test_widget_to_page_coords_null_safety(void **state);
void test_cache_evict_idx_removes_surface(void **state);
void test_cache_evict_idx_null_safety(void **state);
void test_clamp_double_to_int_boundaries(void **state);

/* test_search.c */
void test_search_free_clears_results(void **state);
void test_search_free_null_safety(void **state);
void test_search_clamps_hit_count(void **state);

/* test_outline.c */
void test_outline_loads_shallow(void **state);
void test_outline_loads_at_max_depth(void **state);
void test_outline_refuses_too_deep(void **state);

/* test_log.c */
void test_log_file_hardening(void **state);
void test_log_rejects_symlink(void **state);
void test_log_rotates_at_limit(void **state);

/* test_sessions.c */
void test_sessions_update_renames_session_of_highlighted_document(void **state);

/* test_scroll.c */
void test_scroll_fits_viewport_stays_first_page(void **state);
void test_scroll_at_true_bottom_reports_last_page(void **state);
void test_scroll_ignored_while_loading_or_restoring(void **state);
void test_row_layout_fits_viewport_stays_first_page(void **state);

/* test_document_state.c */
void test_fresh_open_ignores_leftover_state(void **state);
void test_fresh_open_ignores_leftover_last_page(void **state);
void test_session_restore_still_applies_saved_state(void **state);
void test_session_restore_can_land_on_last_page(void **state);

/* test_tab_lifecycle.c */
void test_unload_tab_document_releases_document_resources(void **state);
void test_free_page_cached_arrays_releases_all_arrays(void **state);

/* test_core.c */
void test_signal_handler_terminates_child(void **state);

/* Suppress GLib-GObject validation warnings during tests */
static void suppress_gtk_warnings(const gchar *log_domain, GLogLevelFlags log_level,
                                   const gchar *message, gpointer user_data) {
    (void) user_data;
    if (log_domain && g_str_has_prefix(log_domain, "GLib-GObject")) {
        if (message && g_str_has_prefix(message, "invalid unclassed pointer")) {
            return;
        }
    }
    g_log_default_handler(log_domain, log_level, message, user_data);
}

/* ================================================================
   Main
   ================================================================ */

int main(void) {
    g_log_set_handler("GLib-GObject", G_LOG_LEVEL_WARNING | G_LOG_LEVEL_CRITICAL,
                      suppress_gtk_warnings, NULL);

    /* Point the logging subsystem at a private temp dir for the whole run so
       warnings from MuPDF error paths never touch the real state dir. */
    tests_log_dir = g_dir_make_tmp("siters-tests-log-XXXXXX", NULL);
    g_setenv("SITERS_LOG_DIR", tests_log_dir, TRUE);

    const struct CMUnitTest tests[] = {
        /* create_main_window */
        cmocka_unit_test_setup_teardown(test_create_main_window_calls_gtk_window_new, setup, teardown),
        cmocka_unit_test_setup_teardown(test_create_main_window_title_is_siters, setup, teardown),
        cmocka_unit_test_setup_teardown(test_create_main_window_sets_correct_size, setup, teardown),
        cmocka_unit_test_setup_teardown(test_create_main_window_connects_destroy_signal, setup, teardown),
        cmocka_unit_test_setup_teardown(test_create_main_window_returns_valid_pointer, setup, teardown),
        cmocka_unit_test_setup_teardown(test_create_main_window_initialization_sequence, setup, teardown),
        /* has_link_at */
        cmocka_unit_test(test_has_link_at_inside_rectangle),
        cmocka_unit_test(test_has_link_at_outside_rectangle),
        cmocka_unit_test(test_has_link_at_null_safety),
        /* widget_to_page_coords */
        cmocka_unit_test(test_widget_to_page_coords_inside_page),
        cmocka_unit_test(test_widget_to_page_coords_outside_page),
        cmocka_unit_test(test_widget_to_page_coords_null_safety),
        /* search_free */
        cmocka_unit_test(test_search_free_clears_results),
        cmocka_unit_test(test_search_free_null_safety),
        /* cache_evict_idx */
        cmocka_unit_test(test_cache_evict_idx_removes_surface),
        cmocka_unit_test(test_cache_evict_idx_null_safety),
        /* vulnerability #6: (int) casts of huge doubles */
        cmocka_unit_test(test_clamp_double_to_int_boundaries),
        /* vulnerability #2: link scheme gating */
        cmocka_unit_test(test_is_safe_link_scheme_safe),
        cmocka_unit_test(test_is_safe_link_scheme_unsafe),
        cmocka_unit_test(test_is_safe_link_scheme_malformed),
        /* vulnerability #1: hardened logging */
        cmocka_unit_test(test_log_file_hardening),
        cmocka_unit_test(test_log_rejects_symlink),
        cmocka_unit_test(test_log_rotates_at_limit),
        /* vulnerability #5: search hit-count clamping */
        cmocka_unit_test(test_search_clamps_hit_count),
        /* vulnerability #4: outline depth guard */
        cmocka_unit_test(test_outline_loads_shallow),
        cmocka_unit_test(test_outline_loads_at_max_depth),
        cmocka_unit_test(test_outline_refuses_too_deep),
        /* vulnerability #3: async-signal-safe termination */
        cmocka_unit_test(test_signal_handler_terminates_child),
        /* regression: session rename with a highlighted document row */
        cmocka_unit_test_setup_teardown(test_sessions_update_renames_session_of_highlighted_document, setup, teardown),
        /* regression: opening/restoring must not jump to the last page */
        cmocka_unit_test_setup_teardown(test_scroll_fits_viewport_stays_first_page, setup, teardown),
        cmocka_unit_test_setup_teardown(test_scroll_at_true_bottom_reports_last_page, setup, teardown),
        cmocka_unit_test_setup_teardown(test_scroll_ignored_while_loading_or_restoring, setup, teardown),
        cmocka_unit_test_setup_teardown(test_row_layout_fits_viewport_stays_first_page, setup, teardown),
        /* regression: freshly opened documents carry no leftover state */
        cmocka_unit_test_setup_teardown(test_fresh_open_ignores_leftover_state, setup, teardown),
        cmocka_unit_test_setup_teardown(test_fresh_open_ignores_leftover_last_page, setup, teardown),
        cmocka_unit_test_setup_teardown(test_session_restore_still_applies_saved_state, setup, teardown),
        cmocka_unit_test_setup_teardown(test_session_restore_can_land_on_last_page, setup, teardown),
        /* tier-1 dedup: shared tab teardown helpers */
        cmocka_unit_test(test_unload_tab_document_releases_document_resources),
        cmocka_unit_test(test_free_page_cached_arrays_releases_all_arrays),
    };

    int rc = cmocka_run_group_tests(tests, NULL, NULL);

    g_unsetenv("SITERS_LOG_DIR");
    g_free(tests_log_dir);
    tests_log_dir = NULL;
    return rc;
}