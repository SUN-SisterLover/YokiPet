#include "test.h"

int yokipet_test_failures;

int main(void) {
    test_config();
    test_input();
    test_models();
    test_schedule();
    test_alarm();
    test_shortcut();
    if (yokipet_test_failures) {
        fprintf(stderr, "%d checks failed\n", yokipet_test_failures);
        return 1;
    }
    puts("all core checks passed");
    return 0;
}
