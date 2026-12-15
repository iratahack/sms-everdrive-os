
#include "types.h"
#include "str.h"
#include "sys.h"

u8 str_cmp_len(u8 *str1, u8 *str2, u8 len) {

    while (len--)if (*str1++ != *str2++)return 0;

    return 1;
}

static u8 str_lower(u8 c) {

    if (c >= (u8) 'A' && c <= (u8) 'Z')c |= 0x20;
    return c;
}

u8 str_cmp_len_ncase(u8 *str1, u8 *str2, u8 len) {

    while (len--) {
        if (str_lower(*str1++) != str_lower(*str2++))return 0;
    }

    return 1;
}

u8 str_length(u8 *str) {

    u8 len = 0;
    while (*str++ != 0)len++;
    return len;
}

u8 str_extension(u8 *target, u8 *str) {

    u8 str_len;
    u8 targ_len;

    if (*target == (u8) '.')target++;
    str_len = str_length(str);
    targ_len = str_length(target);
    if (str_len < targ_len)return 0;


    return str_eq_ncase(target, &str[str_len - targ_len]);

}

u8 str_extension_list(u8 **ext_list, u8 *name) {

    while (*ext_list != 0) {
        if (str_extension(*ext_list, name))return 1;
        ext_list++;
    }

    return 0;
}

u8 str_eq_ncase(u8 *str1, u8 *str2) {

    for (;;) {

        if (*str1 == 0 && *str2 == 0)return 1;
        if (str_lower(*str1++) != str_lower(*str2++))return 0;
    }

}

void str_copy(u8 *src, u8 *dst) {

    while (*src != 0)*dst++ = *src++;
    *dst = 0;

}

void str_append(u8 *dst, u8 *src) {

    while (*dst != 0)dst++;
    while (*src != 0)*dst++ = *src++;
    *dst = 0;
}
