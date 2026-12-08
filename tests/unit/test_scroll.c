#include "test_common.h"

/* ================================================================
   Regression: no spurious jump to the last page
   ================================================================
   These tests pin the scroll-driven page tracking. A document that fits the
   viewport, or whose scroll adjustment is still being set up during an
   open/restore, must NOT be classified as "at the very bottom": the buggy
   shortcut matched any scroll position in those situations and jumped the
   page counter (and the saved doc model) to the last page.
   Landing on the last page IS legitimate when the document was scrolled to
   the real bottom, or when a restored session resumes at the page the user
   last read. Only documents opened manually through the Open dialog are
   forced back to page 1 (see the fresh-open section further below). */

/* Helper: minimal multi-page tab for on_scroll_value_changed (mode 0) */
static void setup_tab_scroll_test(TabData *tab, int n_pages) {
    memset(tab, 0, sizeof(*tab));
    tab->layout_mode = 0;
    tab->n_pages = n_pages;
    tab->zoom = 72.0; /* get_ppi_scale → 1.0 */
    tab->scrolled = gtk_scrolled_window_new(NULL, NULL);
    tab->cached_page_widths = g_malloc(sizeof(double) * n_pages);
    tab->cached_page_heights = g_malloc(sizeof(double) * n_pages);
    for (int i = 0; i < n_pages; i++) {
        tab->cached_page_widths[i] = 600.0;
        tab->cached_page_heights[i] = 800.0;
    }
}

static void teardown_tab_scroll_test(TabData *tab) {
    cancel_doc_model_debounce(tab);
    if (tab->h_scrollbar)
        gtk_widget_destroy(tab->h_scrollbar);
    if (tab->scrolled)
        gtk_widget_destroy(tab->scrolled);
    g_free(tab->cached_page_widths);
    g_free(tab->cached_page_heights);
    tab->cached_page_widths = NULL;
    tab->cached_page_heights = NULL;
    tab->scrolled = NULL;
    tab->h_scrollbar = NULL;
    mock_adjustment_value = 0.0;
    mock_vadjustment_obj = NULL;
    mock_sadj_obj = NULL;
    mock_queue_draw_called = 0;
    mock_draw_widget = NULL;
}

/* When the whole document fits the viewport (upper == page_size, so no real
   scroll range), a value-changed at the top must keep the current page on
   page 1. Previously the "at the very bottom" shortcut matched any scroll
   position in that situation and jumped the page counter (and the saved doc
   model) to the last page. */
void test_scroll_fits_viewport_stays_first_page(void **state) {
    (void)state;
    TabData tab;
    setup_tab_scroll_test(&tab, 3);
    GtkAdjustment *adj = GTK_ADJUSTMENT(gtk_adjustment_new(0.0, 0.0, 810.0, 1.0, 1.0, 810.0));
    mock_vadjustment_obj = adj;
    mock_adjustment_value = 0.0;
    tab.cur_page = 0;

    on_scroll_value_changed(adj, &tab);

    assert_int_equal(tab.cur_page, 0);
    g_object_unref(adj);
    teardown_tab_scroll_test(&tab);
}

/* A genuinely scrolled-to-the-bottom document must still pin the current
   page to the last page even after the fit-viewport guard is introduced. */
void test_scroll_at_true_bottom_reports_last_page(void **state) {
    (void)state;
    TabData tab;
    setup_tab_scroll_test(&tab, 3);
    GtkAdjustment *adj = GTK_ADJUSTMENT(gtk_adjustment_new(2700.0, 0.0, 3000.0, 10.0, 10.0, 300.0));
    mock_vadjustment_obj = adj;
    mock_adjustment_value = 2700.0;

    on_scroll_value_changed(adj, &tab);

    assert_int_equal(tab.cur_page, 2);
    g_object_unref(adj);
    teardown_tab_scroll_test(&tab);
}

/* Programmatic scroll adjustments that happen while the document is still
   loading (initial_scroll_pending) or its post-load restore is in flight
   (pending_restore) must not rewrite the current page. */
void test_scroll_ignored_while_loading_or_restoring(void **state) {
    (void)state;
    TabData tab;
    setup_tab_scroll_test(&tab, 3);
    GtkAdjustment *adj = GTK_ADJUSTMENT(gtk_adjustment_new(0.0, 0.0, 810.0, 1.0, 1.0, 810.0));
    mock_vadjustment_obj = adj;
    mock_adjustment_value = 0.0;
    tab.cur_page = 1;

    tab.initial_scroll_pending = TRUE;
    on_scroll_value_changed(adj, &tab);
    assert_int_equal(tab.cur_page, 1);

    tab.initial_scroll_pending = FALSE;
    RestoreState rs;
    memset(&rs, 0, sizeof(rs));
    tab.pending_restore = &rs;
    on_scroll_value_changed(adj, &tab);
    assert_int_equal(tab.cur_page, 1);

    tab.pending_restore = NULL;
    g_object_unref(adj);
    teardown_tab_scroll_test(&tab);
}

/* Row layout (mode 2) uses the horizontal scrollbar: the same fit-range
   guard must keep the page on page 1 when the document is narrower than
   the viewport. */
void test_row_layout_fits_viewport_stays_first_page(void **state) {
    (void)state;
    TabData tab;
    setup_tab_scroll_test(&tab, 3);
    tab.layout_mode = 2;
    GtkAdjustment *adj = GTK_ADJUSTMENT(gtk_adjustment_new(0.0, 0.0, 500.0, 1.0, 1.0, 500.0));
    GtkAdjustment *vadj_other = GTK_ADJUSTMENT(gtk_adjustment_new(0.0, 0.0, 9999.0, 1.0, 1.0, 100.0));
    mock_vadjustment_obj = vadj_other;
    mock_sadj_obj = adj;
    mock_adjustment_value = 0.0;
    tab.h_scrollbar = gtk_scrollbar_new(GTK_ORIENTATION_HORIZONTAL, NULL);
    tab.cur_page = 0;

    on_scroll_value_changed(adj, &tab);

    /* A redraw of the page-drawing area must have been requested (through
       the wrapped gtk_widget_queue_draw, so no real widget is needed). */
    assert_int_equal(tab.cur_page, 0);
    assert_int_equal(mock_queue_draw_called, 1);
    g_object_unref(adj);
    g_object_unref(vadj_other);
    teardown_tab_scroll_test(&tab);
}
