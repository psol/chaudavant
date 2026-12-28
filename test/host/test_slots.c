// SPDX-License-Identifier: MPL-2.0
#include <stdbool.h>
#include <stdio.h>

// Test provisoire : il ne vérifie pas le besoin, il sert seulement à valider le workflow
// GitHub. Le ticket #14 le remplace par de vrais tests.
static bool test_PLG_01_placeholder(void)
{
    return true;
}

int main(void)
{
    bool passed = test_PLG_01_placeholder();
    printf("test_PLG_01_placeholder : %s\n", passed ? "réussi" : "échec");
    return passed ? 0 : 1;
}
