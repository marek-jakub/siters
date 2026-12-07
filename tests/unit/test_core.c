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

/* ================================================================
   Tests for vulnerability #3: async-signal-safe termination
   ================================================================ */

void test_signal_handler_terminates_child(void **state) {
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
