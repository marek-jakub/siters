#include <stdarg.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <setjmp.h> /* IWYU pragma: keep — required by cmocka.h for jmp_buf */
#include <cmocka.h>
#include <gtk/gtk.h>
#include "pdf.h"
#include "test_common.h"

/* Include main.c (renaming its main() away) so the self-pipe signal handling
   internals (install_terminate_handlers, on_terminate_signal, signal_pipe)
   can be exercised from the SIGTERM child-process test below. */
#define main siters_app_main
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../src/main.c"
#pragma GCC diagnostic pop
#undef main

/* Suppress GLib-GObject validation warnings during tests */

/* ================================================================
   Tests for vulnerability #3: async-signal-safe termination
   ================================================================ */

static void test_signal_handler_terminates_child(void **state) {
    (void)state;
    pid_t pid = fork();
    if (pid == 0) {
        /* child: install the self-pipe handlers, deliver SIGTERM, then
           simulate the GTK source draining the pipe (no main loop runs
           here, so terminate_requested() must exit(0) directly). */
        g_setenv("SITERS_CONFIG_DIR", tests_log_dir, TRUE);
        install_terminate_handlers();
        raise(SIGTERM);
        on_terminate_signal(signal_pipe[0], G_IO_IN, NULL);
        _exit(1); /* only reached if termination did not take effect */
    }
    assert_true(pid > 0);
    int status = 0;
    assert_int_equal(waitpid(pid, &status, 0), pid);
    assert_true(WIFEXITED(status));
    assert_int_equal(WEXITSTATUS(status), 0);
}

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
   Regression: freshly opened documents carry no leftover state
   ================================================================
   A document opened through the Open dialog is brand new: it must start at
   the first page with default settings even if a saved document model for
   the same file (same session key, from a past use or a previous app run)
   still exists — including when that leftover saved the LAST page.
   Only session-restored tabs apply the saved state, and a restore may
   legitimately land on the last page if that is where the user last read. */

/* Install an app.document_models table holding a left-pane model for
   file:///tmp/doc.pdf under the "Alpha" session, saved at page
   saved_page, zoom 55, row layout — the leftover a fresh open must ignore. */
static GHashTable *saved_restore_doc_models = NULL;
static gchar *saved_restore_current_session = NULL;
static GtkWidget *saved_restore_left_nb = NULL;
static GtkWidget *saved_restore_right_nb = NULL;

static void setup_app_with_leftover_doc_state(int saved_page) {
    saved_restore_doc_models = app.document_models;
    saved_restore_current_session = app.current_selected_session;
    saved_restore_left_nb = app.left_notebook;
    saved_restore_right_nb = app.right_notebook;

    app.document_models = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
                                                (GDestroyNotify)document_model_free);
    document_model_t *dm = document_model_new();
    document_model_set_url(dm, "file:///tmp/doc.pdf");
    document_model_set_current_page(dm, saved_page);
    document_model_set_zoom(dm, 55.0);
    document_model_set_visualization_mode(dm, 1);
    g_hash_table_insert(app.document_models, g_strdup("Alpha:left:file:///tmp/doc.pdf"), dm);

    app.current_selected_session = g_strdup("Alpha");
    app.left_notebook = NULL;
    app.right_notebook = NULL;
}

static void teardown_app_with_leftover_doc_state(void) {
    g_hash_table_destroy(app.document_models);
    app.document_models = saved_restore_doc_models;
    g_free(app.current_selected_session);
    app.current_selected_session = saved_restore_current_session;
    app.left_notebook = saved_restore_left_nb;
    app.right_notebook = saved_restore_right_nb;
}

static void setup_tab_restore_test(TabData *tab) {
    memset(tab, 0, sizeof(*tab));
    tab->is_helper = FALSE;
    tab->n_pages = 20;
    tab->zoom = 96.0;
    tab->layout_mode = 0;
    tab->current_file = g_strdup("/tmp/doc.pdf");
}

static void teardown_tab_restore_test(TabData *tab) {
    cancel_tab_restore(tab);
    g_free(tab->current_file);
    tab->current_file = NULL;
}

static void test_fresh_open_ignores_leftover_state(void **state) {
    (void)state;
    setup_app_with_leftover_doc_state(8);

    TabData tab;
    setup_tab_restore_test(&tab);
    tab.fresh_open = TRUE;

    /* A leftover "Alpha:left:...:doc.pdf" model exists (page 8, zoom 55,
       row layout) but the fresh open must land on page 1 with defaults. */
    restore_document_model_to_tab(&tab);

    assert_int_equal(tab.cur_page, 0);
    assert_true(fabs(tab.zoom - 96.0) < 0.001);
    assert_int_equal(tab.layout_mode, 0);
    assert_non_null(tab.pending_restore);

    teardown_tab_restore_test(&tab);
    teardown_app_with_leftover_doc_state();
}

static void test_session_restore_still_applies_saved_state(void **state) {
    (void)state;
    setup_app_with_leftover_doc_state(8);

    TabData tab;
    setup_tab_restore_test(&tab);

    /* Not fresh: restoring a session tab must keep applying the saved page,
       zoom and layout (page 8 -> cur_page 7, zoom 55, row layout 1). */
    restore_document_model_to_tab(&tab);

    assert_int_equal(tab.cur_page, 7);
    assert_true(fabs(tab.zoom - 55.0) < 0.001);
    assert_int_equal(tab.layout_mode, 1);

    teardown_tab_restore_test(&tab);
    teardown_app_with_leftover_doc_state();
}

/* The leftover saved position is the LAST page (n_pages = 20). A fresh open
   must still land on page 1 — it must never land on the last page. */
static void test_fresh_open_ignores_leftover_last_page(void **state) {
    (void)state;
    setup_app_with_leftover_doc_state(20);

    TabData tab;
    setup_tab_restore_test(&tab);
    tab.fresh_open = TRUE;

    restore_document_model_to_tab(&tab);

    assert_int_equal(tab.cur_page, 0);
    assert_true(fabs(tab.zoom - 96.0) < 0.001);
    assert_non_null(tab.pending_restore);

    teardown_tab_restore_test(&tab);
    teardown_app_with_leftover_doc_state();
}

/* A session-restored tab whose saved position is the LAST page must
   legitimately resume on the last page — only manually opened documents are
   forced back to page 1. */
static void test_session_restore_can_land_on_last_page(void **state) {
    (void)state;
    setup_app_with_leftover_doc_state(20);

    TabData tab;
    setup_tab_restore_test(&tab);

    restore_document_model_to_tab(&tab);

    assert_int_equal(tab.cur_page, 19);
    assert_true(fabs(tab.zoom - 55.0) < 0.001);
    assert_int_equal(tab.layout_mode, 1);
    assert_non_null(tab.pending_restore);

    teardown_tab_restore_test(&tab);
    teardown_app_with_leftover_doc_state();
}

/* ================================================================
   Tier-1 dedup: shared tab teardown helpers
   ================================================================
   unload_tab_document() is the single unload path every tab close/switch now
   goes through, and free_page_cached_arrays() is the shared page-geometry
   teardown it calls. These pin that the helpers free and NULL every
   allocation they own (no leaks, no dangling pointers), matching what the
   duplicated per-site blocks used to do by hand. */

static void test_unload_tab_document_releases_document_resources(void **state) {
    (void)state;
    TabData tab;
    memset(&tab, 0, sizeof(tab));
    tab.n_pages = 2;

    /* Cached page geometry a loaded document owns */
    tab.cached_page_widths  = g_malloc(sizeof(double) * tab.n_pages);
    tab.cached_page_heights = g_malloc(sizeof(double) * tab.n_pages);
    tab.cached_page_x0      = g_malloc(sizeof(double) * tab.n_pages);
    tab.cached_page_y0      = g_malloc(sizeof(double) * tab.n_pages);

    /* A rendered page surface held in the page cache */
    tab.page_cache = g_malloc0(sizeof(cairo_surface_t *) * tab.n_pages);
    tab.page_cache[0] = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 4, 4);
    tab.total_cache_bytes = 4 * 4 * 4;

    /* Per-page link chains — each entry of page_links is its own chain, and
       pdfr_free_links() walks the whole chain, so the two fabricated links
       must be independent (no shared nodes). */
    PdfrLink *l2 = g_malloc0(sizeof(PdfrLink));
    l2->uri = g_strdup("https://example.com/");
    PdfrLink *l1 = g_malloc0(sizeof(PdfrLink));
    l1->named_dest = g_strdup("chapter-1");
    tab.page_links = g_malloc(sizeof(PdfrLink *) * 2);
    tab.page_links[0] = l1;
    tab.page_links[1] = l2;
    tab.page_links_n = 2;

    /* In-flight search state */
    tab.search_results = g_malloc0(sizeof(*tab.search_results));
    tab.search_results[0].rects = g_malloc(sizeof(PdfrRect));
    tab.search_results_n = 1;
    tab.search_text = g_strdup("needle");

    /* doc is NULL so the MuPDF path is never touched; pdfr_close(NULL) is a
       no-op, matching a tab whose document failed to open. */
    unload_tab_document(&tab);

    assert_null(tab.cached_page_widths);
    assert_null(tab.cached_page_heights);
    assert_null(tab.cached_page_x0);
    assert_null(tab.cached_page_y0);
    assert_null(tab.page_cache);
    assert_int_equal(tab.total_cache_bytes, 0);
    assert_null(tab.page_links);
    assert_int_equal(tab.page_links_n, 0);
    assert_null(tab.search_results);
    assert_int_equal(tab.search_results_n, 0);
    assert_null(tab.search_text);
    assert_null(tab.doc);

    /* NULL tab must be a safe no-op (the shared helper guards first). */
    unload_tab_document(NULL);
}

static void test_free_page_cached_arrays_releases_all_arrays(void **state) {
    (void)state;

    /* NULL tab must be a safe no-op (the shared helper guards first). */
    free_page_cached_arrays(NULL);

    TabData tab;
    memset(&tab, 0, sizeof(tab));
    tab.cached_page_widths  = g_malloc(sizeof(double) * 3);
    tab.cached_page_heights = g_malloc(sizeof(double) * 3);
    tab.cached_page_x0      = g_malloc(sizeof(double) * 3);
    tab.cached_page_y0      = g_malloc(sizeof(double) * 3);

    free_page_cached_arrays(&tab);

    assert_null(tab.cached_page_widths);
    assert_null(tab.cached_page_heights);
    assert_null(tab.cached_page_x0);
    assert_null(tab.cached_page_y0);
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
        /* vulnerability #3: async-signal-safe termination */
        cmocka_unit_test(test_signal_handler_terminates_child),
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










