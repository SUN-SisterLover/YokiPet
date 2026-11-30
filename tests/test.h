#ifndef YOKIPET_TEST_H
#define YOKIPET_TEST_H

#include <stdio.h>

extern int yokipet_test_failures;
#define CHECK(value) do { if (!(value)) { \
    fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #value); \
    yokipet_test_failures++; \
} } while (0)

void test_config(void);
void test_input(void);
void test_models(void);
void test_schedule(void);
void test_alarm(void);
void test_shortcut(void);

#endif
