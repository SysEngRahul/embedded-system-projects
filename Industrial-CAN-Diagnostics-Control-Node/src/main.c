/**
 * @file main.c
 * @brief Entry point for the Industrial CAN Diagnostics & Control Node.
 *        All real work happens in app/application.c - see
 *        docs/ARCHITECTURE.md for the system-level design.
 */
#include "app/application.h"

int main(void)
{
    application_init();
    application_run();   /* never returns */
    return 0;
}
