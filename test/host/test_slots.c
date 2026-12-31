// SPDX-License-Identifier: MPL-2.0
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

// Test provisoire : il ne vérifie pas le besoin, il sert seulement à valider le workflow
// GitHub. Le ticket #14 le remplace par de vrais tests.
static void test_PLG_01_placeholder(void)
{
    TEST_PASS();
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_PLG_01_placeholder);
    return UNITY_END();
}
