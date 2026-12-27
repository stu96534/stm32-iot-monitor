#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "shtc3_calc.h"

typedef struct
{
    uint8_t data[3];
    size_t len;
    uint8_t expected;
} TestCase;

typedef struct
{
    uint16_t raw;
    int16_t expected;
} TempTestCase;

typedef struct
{
    uint16_t raw;
    uint16_t expected;
} RhTestCase;

typedef struct
{
    uint16_t rh;
    int16_t temp;
    const char *expected;
} FormatTestCase;

static char test_buf[32];

#include <stdio.h>
#include "shtc3_calc.h"

static int test_crc8(void)
{
    // 放入步驟 2 已完成的 CRC 測試
    TestCase cases[] = {
    {{0x00}, 1, 0xAC},
    {{0xBE, 0xEF}, 2, 0x92},
    {{0x08, 0x87}, 2, 0x5B}
};
    
uint8_t case_len = sizeof(cases)/ sizeof(cases[0]);
    for(uint8_t i = 0; i < case_len; i++){
        uint8_t actual = shtc3_crc8(cases[i].data, cases[i].len);
        
            if (actual != cases[i].expected)
            {
                    printf("FAIL: expected=0x%02X actual=0x%02X\n",
                           cases[i].expected, actual);
                    return 1; 
            }
        }
        printf("PASS\n");
        return 0;
}

static int test_rh_100(void)
{
    // 濕度換算測試
    RhTestCase rh_case[3] = { {0x0000, 0}, {0x8000, 5000}, {0xFFFF, 9999}};
    
    uint8_t case_len = sizeof(rh_case)/ sizeof(rh_case[0]);
    for(uint8_t i = 0; i < case_len; i++){
        uint16_t actual = rh_100(rh_case[i].raw);
        
            if (actual != rh_case[i].expected)
            {
                    printf("FAIL: expected=%d actual=%d\n",
                           rh_case[i].expected, actual);
                    return 1; 
            }
        }
        printf("PASS\n");

    return 0;
}

static int test_temp_100(void)
{
    // 溫度換算測試
    TempTestCase temp_case[3] = { {0x0000, -4500}, {0x8000, 4250}, {0xFFFF, 12999}};
    
    uint8_t case_len = sizeof(temp_case)/ sizeof(temp_case[0]);
    for(uint8_t i = 0; i < case_len; i++){
        int16_t actual = temp_100(temp_case[i].raw);
        
            if (actual != temp_case[i].expected)
            {
                    printf("FAIL: expected=%d actual=%d\n",
                           temp_case[i].expected, actual);
                    return 1; 
            }
        }
        printf("PASS\n");
    return 0;
}

static int test_format(void)
{
    // 小數字串格式化測試
    FormatTestCase format_case[] = {
        {4120, 2543, "T=+25.43 C RH=41.20 %"},
        {0, -5, "T=-0.05 C RH=0.00 %"},
        {9999, -1234, "T=-12.34 C RH=99.99 %"},
        {0, 0, "T=+0.00 C RH=0.00 %"},
        {900, -100, "T=-1.00 C RH=9.00 %"},
        {5006, 1, "T=+0.01 C RH=50.06 %"},
        {4506, -1, "T=-0.01 C RH=45.06 %"},
        {10000, 2305, "T=+23.05 C RH=100.00 %"},
        {10000, -4000, "T=-40.00 C RH=100.00 %"},
        {10000, 12500, "T=+125.00 C RH=100.00 %"}
    };
    uint8_t case_len = sizeof(format_case)/ sizeof(format_case[0]);
    for(uint8_t i = 0; i < case_len; i++){
        int actual = format_rh_temp(test_buf, sizeof(test_buf), format_case[i].rh, format_case[i].temp);
        
            if (actual < 0 ||
    (size_t)actual >= sizeof(test_buf) ||
    strcmp(test_buf, format_case[i].expected) != 0)
{
    printf("FAIL: expected=%s actual=%s\n",
           format_case[i].expected, test_buf);

    return 1;
}
        }
        printf("PASS\n");
    return 0;
}

int main(void)
{
    int failures = 0;

    failures += test_crc8();
    failures += test_rh_100();
    failures += test_temp_100();
    failures += test_format();

    if (failures == 0)
    {
        printf("ALL TESTS PASS\n");
    }
    else
    {
        printf("FAILED: %d test groups\n", failures);
    }

    return failures != 0;
}
