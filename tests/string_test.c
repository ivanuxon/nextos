#include "check.h"
#include <stddef.h>

size_t strlen(const char *s);

int main(void) {
    CHECK_INT(strlen(""), 0);
    CHECK_INT(strlen("NextOS"), 6);
    CHECK_INT(strlen("USB HID Mouse"), 13);
    return check_report("string_test");
}
