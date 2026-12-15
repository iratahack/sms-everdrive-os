/* 
 * File:   str.h
 * Author: krik
 *
 * Created on November 11, 2013, 10:59 PM
 */

#ifndef STR_H
#define	STR_H

#include "types.h"

u8 str_cmp_len(u8 *str1, u8 *str2, u8 len);
u8 str_cmp_len_ncase(u8 *str1, u8 *str2, u8 len);
u8 str_length(u8 *str);
u8 str_extension(u8 *target, u8 *str);
u8 str_eq_ncase(u8 *str1, u8 *str2);
u8 str_extension_list(u8 **ext_list, u8 *name);
void str_copy(u8 *src, u8 *dst);
void str_append(u8 *dst, u8 *src);
 
#endif	/* STR_H */

