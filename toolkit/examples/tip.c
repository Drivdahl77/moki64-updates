// Works out a tip. It shows text fields, a check box and numbers with a point.
#include "moki.h"
#include <stdlib.h>

static char bill[16] = "48.50";
static char percent[8] = "18";
static int  split;                      // 1: two people share it

void app_start(void)
{
    mk_window("Tip calculator", 360, 240);
    mk_focus(bill);
}

void app_draw(void)
{
    double amount = atof(bill);
    double tip = amount * atof(percent) / 100;
    double total = amount + tip;

    mk_text(20, 24, "The bill");
    mk_field(140, 20, 120, bill, sizeof bill);
    mk_text(20, 62, "Tip, percent");
    mk_field(140, 58, 60, percent, sizeof percent);
    mk_check(20, 98, "Split between two people", &split);

    if (split) total = total / 2;

    mk_text(20, 142, "Tip: $%.2f", tip);
    mk_size(MK_BIG);
    mk_text(20, 170, split ? "Each pays $%.2f" : "Total: $%.2f", total);
}
