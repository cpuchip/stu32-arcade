/* SPDX-License-Identifier: MIT */
/* a title as it first opens: AIM, SNAKE and SALVO (the others' are drawn by their own harness) */
#include APP_FILE
#include "look.h"

int main(void)
{
    static CTX c;
    APP.start(&c);
    show(&APP, &c, "title");
    return 0;
}
