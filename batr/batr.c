#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "config.h"

int main(int argc, char *argv[]) {
    FILE *f_sta = fopen(BATT_STA, "r");
    if (!f_sta) return 1;

    char sta_buf[16];
    if (!fgets(sta_buf, sizeof(sta_buf), f_sta)) {
        fclose(f_sta);
        return 1;
    }
    fclose(f_sta);

    /* The "Gatekeeper" Logic: Check if Discharging */
    int is_discharging = (sta_buf[0] == 'D');

    /* If called with -c (check mode), just return exit code */
    if (argc > 1 && strcmp(argv[1], "-c") == 0) {
        return is_discharging ? 0 : 1;
    }

    /* Otherwise, output for the bar (One-shot mode) */
    if (is_discharging) return 0;
    else return 1;
}
