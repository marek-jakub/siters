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
    };

    int rc = cmocka_run_group_tests(tests, NULL, NULL);

    g_unsetenv("SITERS_LOG_DIR");
    g_free(tests_log_dir);
    tests_log_dir = NULL;
    return rc;
}












