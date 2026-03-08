#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <string.h>
#include "config.h"

int main(void) {
    FILE *f_cap, *f_sta;
    char cap_buf[16], sta_buf[32], time_buf[64];
    time_t now;
    struct tm *t;

    f_cap = fopen(BATT_CAP, "r");
    f_sta = fopen(BATT_STA, "r");

    if (!f_cap || !f_sta) {
        fprintf(stderr, "barr: error opening sysfs. check config.h paths.\n");
        return 1;
    }

    setvbuf(stdout, NULL, _IOLBF, 0);

    while (1) {
        rewind(f_cap);
        rewind(f_sta);

        if (fgets(cap_buf, sizeof(cap_buf), f_cap) && 
            fgets(sta_buf, sizeof(sta_buf), f_sta)) {
            
            cap_buf[strcspn(cap_buf, "\n")] = 0;
            sta_buf[strcspn(sta_buf, "\n")] = 0;

            const char *icon = (sta_buf[0] == 'D') ? ICON_DISCHARGING : ICON_CHARGING;

            time(&now);
            t = localtime(&now);
            strftime(time_buf, sizeof(time_buf), TIME_FMT, t);

            printf("%s%s%s%% %s\n", 
                   time_buf, SEPARATOR, cap_buf, icon);
        }

        sleep(INTERVAL);
    }

    fclose(f_cap);
    fclose(f_sta);
    return 0;
}
