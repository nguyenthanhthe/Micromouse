#include "app_fsm.h"
#include "bsp.h"

int main(void)
{
    bsp_init();
    app_init();
    for (;;) {
        app_loop();
    }
}
