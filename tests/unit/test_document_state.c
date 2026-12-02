#include "test_common.h"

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

void test_fresh_open_ignores_leftover_state(void **state) {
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

void test_session_restore_still_applies_saved_state(void **state) {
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
void test_fresh_open_ignores_leftover_last_page(void **state) {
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
void test_session_restore_can_land_on_last_page(void **state) {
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
