/**
 * \author Mr.Nobody
 * \file Sdmmc_Pins.h
 * \ingroup Sdmmc
 * \brief Sdmmc module pin enumerations (generated)
 *
 * Generated from the STM32CubeMX database (gen_sdmmc_pins_h7.py, kept outside the
 * repository, see the module README) for the classic STM32H7 lines in scope of this
 * branch (H723/H725/H730/H733/H735/H742/H743/H745/H747/H750/H753/H755/H757/H7A3/H7B0/H7B3,
 * including the Q variants) and for STM32H7R / STM32H7S (H7R3/H7R7/H7S3/H7S7, Ral family
 * STM32H7RS, AB#2201);
 * do not edit by hand. Card detect / write protect are plain GPIO pins (no SDMMC alternate
 * function exists for them in the CubeMX database) and are therefore configured through
 * gpio_PinId_t directly in Sdmmc_Config_t, not through an enumeration of this file.
 *
 * Every SDMMC1 / SDMMC2 signal of this file exists on all classic STM32H7 lines and on
 * STM32H7R / STM32H7S, except the data pins noted at sdmmc_DataPin_t (SDMMC1 D0 on PB13 and
 * the GPIOG pins of SDMMC2, CubeMX database: absent on the H742/H743/H745/H747/H750/H753/H755/
 * H757 packages), so most items need no CMSIS device-line guard. On STM32H7R / STM32H7S most
 * SDMMC1 signals use AF11 instead of AF12 (CK, CMD, D0, D1, D3, D6, D7) and SDMMC1 D0 on PB13
 * uses AF6: these items have one value per family, selected by the CMSIS device line.
 *
 */

#ifndef SDMMC_SDMMC_PINS_H
#define SDMMC_SDMMC_PINS_H
/* ============================== INCLUDES ================================== */
#include "Gpio_Port.h"                      /* GPIO Port module definitions   */
/* ============================== TYPEDEFS ================================== */

/**
 * \brief List of clock (SDMMC_CK) pins of the SDMMC instances (STM32CubeMX database,
 *        every item below exists on all 16 classic STM32H7 lines of this branch and on
 *        STM32H7R / STM32H7S, SDMMC1 CK PC12 with AF11 there)
 */
typedef enum
{
#if defined(STM32H7R3xx) || \
    defined(STM32H7R7xx) || \
    defined(STM32H7S3xx) || \
    defined(STM32H7S7xx)
    SDMMC_CK_PIN_SDMMC1_PC12 = SDMMC_PIN_BIT_MASK_ENCODE( SDMMC_PERIPH_1  , GPIO_PORT_C  , GPIO_PIN_ID_12 , GPIO_ALT_FUNC_11  ), /**< SDMMC1 CK pin PC12 */
#else
    SDMMC_CK_PIN_SDMMC1_PC12 = SDMMC_PIN_BIT_MASK_ENCODE( SDMMC_PERIPH_1  , GPIO_PORT_C  , GPIO_PIN_ID_12 , GPIO_ALT_FUNC_12  ), /**< SDMMC1 CK pin PC12 */
#endif
    SDMMC_CK_PIN_SDMMC2_PC1  = SDMMC_PIN_BIT_MASK_ENCODE( SDMMC_PERIPH_2  , GPIO_PORT_C  , GPIO_PIN_ID_1  , GPIO_ALT_FUNC_9   ), /**< SDMMC2 CK pin PC1 */
    SDMMC_CK_PIN_SDMMC2_PD6  = SDMMC_PIN_BIT_MASK_ENCODE( SDMMC_PERIPH_2  , GPIO_PORT_D  , GPIO_PIN_ID_6  , GPIO_ALT_FUNC_11  ), /**< SDMMC2 CK pin PD6 */
    SDMMC_CK_PIN_UNUSED      = SDMMC_PIN_BIT_MASK_ENCODE( SDMMC_PERIPH_CNT, GPIO_PORT_CNT, GPIO_PIN_ID_CNT, GPIO_ALT_FUNC_CNT )  /**< Unused */
}   sdmmc_ClkPin_t;


/**
 * \brief List of command (SDMMC_CMD) pins of the SDMMC instances (STM32CubeMX database,
 *        every item below exists on all 16 classic STM32H7 lines of this branch and on
 *        STM32H7R / STM32H7S, SDMMC1 CMD PD2 with AF11 there)
 */
typedef enum
{
#if defined(STM32H7R3xx) || \
    defined(STM32H7R7xx) || \
    defined(STM32H7S3xx) || \
    defined(STM32H7S7xx)
    SDMMC_CMD_PIN_SDMMC1_PD2 = SDMMC_PIN_BIT_MASK_ENCODE( SDMMC_PERIPH_1  , GPIO_PORT_D  , GPIO_PIN_ID_2  , GPIO_ALT_FUNC_11  ), /**< SDMMC1 CMD pin PD2 */
#else
    SDMMC_CMD_PIN_SDMMC1_PD2 = SDMMC_PIN_BIT_MASK_ENCODE( SDMMC_PERIPH_1  , GPIO_PORT_D  , GPIO_PIN_ID_2  , GPIO_ALT_FUNC_12  ), /**< SDMMC1 CMD pin PD2 */
#endif
    SDMMC_CMD_PIN_SDMMC2_PA0 = SDMMC_PIN_BIT_MASK_ENCODE( SDMMC_PERIPH_2  , GPIO_PORT_A  , GPIO_PIN_ID_0  , GPIO_ALT_FUNC_9   ), /**< SDMMC2 CMD pin PA0 */
    SDMMC_CMD_PIN_SDMMC2_PD7 = SDMMC_PIN_BIT_MASK_ENCODE( SDMMC_PERIPH_2  , GPIO_PORT_D  , GPIO_PIN_ID_7  , GPIO_ALT_FUNC_11  ), /**< SDMMC2 CMD pin PD7 */
    SDMMC_CMD_PIN_UNUSED     = SDMMC_PIN_BIT_MASK_ENCODE( SDMMC_PERIPH_CNT, GPIO_PORT_CNT, GPIO_PIN_ID_CNT, GPIO_ALT_FUNC_CNT )  /**< Unused */
}   sdmmc_CmdPin_t;


/**
 * \brief List of data (SDMMC_Dn) pins of the SDMMC instances (STM32CubeMX database).
 *        SDMMC1 D0 on PB13 and the alternate GPIOG pins of SDMMC2 (PG9/PG10/PG12/PG13/PG14)
 *        exist only on the H72x / H73x / H7Ax / H7Bx lines (including their Q variants) and on
 *        STM32H7R / STM32H7S and are guarded by the CMSIS device line accordingly; every other
 *        item exists on all classic STM32H7 lines of this branch and on STM32H7R / STM32H7S.
 *        The SDMMC1 items have one block per family: STM32H7R / STM32H7S use AF11 for D0 PC8,
 *        D1 PC9, D3 PC11, D6 PC6, D7 PC7 and AF6 for D0 PB13 (AF12 on the classic lines).
 */
typedef enum
{
#if defined(STM32H7R3xx) || \
    defined(STM32H7R7xx) || \
    defined(STM32H7S3xx) || \
    defined(STM32H7S7xx)
    SDMMC_DATA_PIN_SDMMC1_D0_PC8  = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 0   , SDMMC_PERIPH_1  , GPIO_PORT_C  , GPIO_PIN_ID_8  , GPIO_ALT_FUNC_11  ), /**< SDMMC1 data line 0 pin PC8 */
    SDMMC_DATA_PIN_SDMMC1_D0_PB13 = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 0   , SDMMC_PERIPH_1  , GPIO_PORT_B  , GPIO_PIN_ID_13 , GPIO_ALT_FUNC_6   ), /**< SDMMC1 data line 0 pin PB13 */
    SDMMC_DATA_PIN_SDMMC1_D1_PC9  = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 1   , SDMMC_PERIPH_1  , GPIO_PORT_C  , GPIO_PIN_ID_9  , GPIO_ALT_FUNC_11  ), /**< SDMMC1 data line 1 pin PC9 */
    SDMMC_DATA_PIN_SDMMC1_D2_PC10 = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 2   , SDMMC_PERIPH_1  , GPIO_PORT_C  , GPIO_PIN_ID_10 , GPIO_ALT_FUNC_12  ), /**< SDMMC1 data line 2 pin PC10 */
    SDMMC_DATA_PIN_SDMMC1_D3_PC11 = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 3   , SDMMC_PERIPH_1  , GPIO_PORT_C  , GPIO_PIN_ID_11 , GPIO_ALT_FUNC_11  ), /**< SDMMC1 data line 3 pin PC11 */
    SDMMC_DATA_PIN_SDMMC1_D4_PB8  = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 4   , SDMMC_PERIPH_1  , GPIO_PORT_B  , GPIO_PIN_ID_8  , GPIO_ALT_FUNC_12  ), /**< SDMMC1 data line 4 pin PB8 */
    SDMMC_DATA_PIN_SDMMC1_D5_PB9  = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 5   , SDMMC_PERIPH_1  , GPIO_PORT_B  , GPIO_PIN_ID_9  , GPIO_ALT_FUNC_12  ), /**< SDMMC1 data line 5 pin PB9 */
    SDMMC_DATA_PIN_SDMMC1_D6_PC6  = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 6   , SDMMC_PERIPH_1  , GPIO_PORT_C  , GPIO_PIN_ID_6  , GPIO_ALT_FUNC_11  ), /**< SDMMC1 data line 6 pin PC6 */
    SDMMC_DATA_PIN_SDMMC1_D7_PC7  = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 7   , SDMMC_PERIPH_1  , GPIO_PORT_C  , GPIO_PIN_ID_7  , GPIO_ALT_FUNC_11  ), /**< SDMMC1 data line 7 pin PC7 */
#else
    SDMMC_DATA_PIN_SDMMC1_D0_PC8  = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 0   , SDMMC_PERIPH_1  , GPIO_PORT_C  , GPIO_PIN_ID_8  , GPIO_ALT_FUNC_12  ), /**< SDMMC1 data line 0 pin PC8 */
#if defined(STM32H723xx)  || \
    defined(STM32H725xx)  || \
    defined(STM32H730xx)  || \
    defined(STM32H730xxQ) || \
    defined(STM32H733xx)  || \
    defined(STM32H735xx)  || \
    defined(STM32H7A3xx)  || \
    defined(STM32H7A3xxQ) || \
    defined(STM32H7B0xx)  || \
    defined(STM32H7B0xxQ) || \
    defined(STM32H7B3xx)  || \
    defined(STM32H7B3xxQ)
    SDMMC_DATA_PIN_SDMMC1_D0_PB13 = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 0   , SDMMC_PERIPH_1  , GPIO_PORT_B  , GPIO_PIN_ID_13 , GPIO_ALT_FUNC_12  ), /**< SDMMC1 data line 0 pin PB13 */
#endif
    SDMMC_DATA_PIN_SDMMC1_D1_PC9  = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 1   , SDMMC_PERIPH_1  , GPIO_PORT_C  , GPIO_PIN_ID_9  , GPIO_ALT_FUNC_12  ), /**< SDMMC1 data line 1 pin PC9 */
    SDMMC_DATA_PIN_SDMMC1_D2_PC10 = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 2   , SDMMC_PERIPH_1  , GPIO_PORT_C  , GPIO_PIN_ID_10 , GPIO_ALT_FUNC_12  ), /**< SDMMC1 data line 2 pin PC10 */
    SDMMC_DATA_PIN_SDMMC1_D3_PC11 = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 3   , SDMMC_PERIPH_1  , GPIO_PORT_C  , GPIO_PIN_ID_11 , GPIO_ALT_FUNC_12  ), /**< SDMMC1 data line 3 pin PC11 */
    SDMMC_DATA_PIN_SDMMC1_D4_PB8  = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 4   , SDMMC_PERIPH_1  , GPIO_PORT_B  , GPIO_PIN_ID_8  , GPIO_ALT_FUNC_12  ), /**< SDMMC1 data line 4 pin PB8 */
    SDMMC_DATA_PIN_SDMMC1_D5_PB9  = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 5   , SDMMC_PERIPH_1  , GPIO_PORT_B  , GPIO_PIN_ID_9  , GPIO_ALT_FUNC_12  ), /**< SDMMC1 data line 5 pin PB9 */
    SDMMC_DATA_PIN_SDMMC1_D6_PC6  = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 6   , SDMMC_PERIPH_1  , GPIO_PORT_C  , GPIO_PIN_ID_6  , GPIO_ALT_FUNC_12  ), /**< SDMMC1 data line 6 pin PC6 */
    SDMMC_DATA_PIN_SDMMC1_D7_PC7  = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 7   , SDMMC_PERIPH_1  , GPIO_PORT_C  , GPIO_PIN_ID_7  , GPIO_ALT_FUNC_12  ), /**< SDMMC1 data line 7 pin PC7 */
#endif
    SDMMC_DATA_PIN_SDMMC2_D0_PB14 = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 0   , SDMMC_PERIPH_2  , GPIO_PORT_B  , GPIO_PIN_ID_14 , GPIO_ALT_FUNC_9   ), /**< SDMMC2 data line 0 pin PB14 */
#if defined(STM32H723xx)  || \
    defined(STM32H725xx)  || \
    defined(STM32H730xx)  || \
    defined(STM32H730xxQ) || \
    defined(STM32H733xx)  || \
    defined(STM32H735xx)  || \
    defined(STM32H7A3xx)  || \
    defined(STM32H7A3xxQ) || \
    defined(STM32H7B0xx)  || \
    defined(STM32H7B0xxQ) || \
    defined(STM32H7B3xx)  || \
    defined(STM32H7B3xxQ) || \
    defined(STM32H7R3xx)  || \
    defined(STM32H7R7xx)  || \
    defined(STM32H7S3xx)  || \
    defined(STM32H7S7xx)
    SDMMC_DATA_PIN_SDMMC2_D0_PG9  = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 0   , SDMMC_PERIPH_2  , GPIO_PORT_G  , GPIO_PIN_ID_9  , GPIO_ALT_FUNC_11  ), /**< SDMMC2 data line 0 pin PG9 */
#endif
    SDMMC_DATA_PIN_SDMMC2_D1_PB15 = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 1   , SDMMC_PERIPH_2  , GPIO_PORT_B  , GPIO_PIN_ID_15 , GPIO_ALT_FUNC_9   ), /**< SDMMC2 data line 1 pin PB15 */
#if defined(STM32H723xx)  || \
    defined(STM32H725xx)  || \
    defined(STM32H730xx)  || \
    defined(STM32H730xxQ) || \
    defined(STM32H733xx)  || \
    defined(STM32H735xx)  || \
    defined(STM32H7A3xx)  || \
    defined(STM32H7A3xxQ) || \
    defined(STM32H7B0xx)  || \
    defined(STM32H7B0xxQ) || \
    defined(STM32H7B3xx)  || \
    defined(STM32H7B3xxQ) || \
    defined(STM32H7R3xx)  || \
    defined(STM32H7R7xx)  || \
    defined(STM32H7S3xx)  || \
    defined(STM32H7S7xx)
    SDMMC_DATA_PIN_SDMMC2_D1_PG10 = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 1   , SDMMC_PERIPH_2  , GPIO_PORT_G  , GPIO_PIN_ID_10 , GPIO_ALT_FUNC_11  ), /**< SDMMC2 data line 1 pin PG10 */
#endif
    SDMMC_DATA_PIN_SDMMC2_D2_PB3  = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 2   , SDMMC_PERIPH_2  , GPIO_PORT_B  , GPIO_PIN_ID_3  , GPIO_ALT_FUNC_9   ), /**< SDMMC2 data line 2 pin PB3 */
    SDMMC_DATA_PIN_SDMMC2_D2_PG11 = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 2   , SDMMC_PERIPH_2  , GPIO_PORT_G  , GPIO_PIN_ID_11 , GPIO_ALT_FUNC_10  ), /**< SDMMC2 data line 2 pin PG11 */
    SDMMC_DATA_PIN_SDMMC2_D3_PB4  = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 3   , SDMMC_PERIPH_2  , GPIO_PORT_B  , GPIO_PIN_ID_4  , GPIO_ALT_FUNC_9   ), /**< SDMMC2 data line 3 pin PB4 */
#if defined(STM32H723xx)  || \
    defined(STM32H725xx)  || \
    defined(STM32H730xx)  || \
    defined(STM32H730xxQ) || \
    defined(STM32H733xx)  || \
    defined(STM32H735xx)  || \
    defined(STM32H7A3xx)  || \
    defined(STM32H7A3xxQ) || \
    defined(STM32H7B0xx)  || \
    defined(STM32H7B0xxQ) || \
    defined(STM32H7B3xx)  || \
    defined(STM32H7B3xxQ) || \
    defined(STM32H7R3xx)  || \
    defined(STM32H7R7xx)  || \
    defined(STM32H7S3xx)  || \
    defined(STM32H7S7xx)
    SDMMC_DATA_PIN_SDMMC2_D3_PG12 = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 3   , SDMMC_PERIPH_2  , GPIO_PORT_G  , GPIO_PIN_ID_12 , GPIO_ALT_FUNC_10  ), /**< SDMMC2 data line 3 pin PG12 */
#endif
    SDMMC_DATA_PIN_SDMMC2_D4_PB8  = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 4   , SDMMC_PERIPH_2  , GPIO_PORT_B  , GPIO_PIN_ID_8  , GPIO_ALT_FUNC_10  ), /**< SDMMC2 data line 4 pin PB8 */
    SDMMC_DATA_PIN_SDMMC2_D5_PB9  = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 5   , SDMMC_PERIPH_2  , GPIO_PORT_B  , GPIO_PIN_ID_9  , GPIO_ALT_FUNC_10  ), /**< SDMMC2 data line 5 pin PB9 */
    SDMMC_DATA_PIN_SDMMC2_D6_PC6  = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 6   , SDMMC_PERIPH_2  , GPIO_PORT_C  , GPIO_PIN_ID_6  , GPIO_ALT_FUNC_10  ), /**< SDMMC2 data line 6 pin PC6 */
#if defined(STM32H723xx)  || \
    defined(STM32H725xx)  || \
    defined(STM32H730xx)  || \
    defined(STM32H730xxQ) || \
    defined(STM32H733xx)  || \
    defined(STM32H735xx)  || \
    defined(STM32H7A3xx)  || \
    defined(STM32H7A3xxQ) || \
    defined(STM32H7B0xx)  || \
    defined(STM32H7B0xxQ) || \
    defined(STM32H7B3xx)  || \
    defined(STM32H7B3xxQ) || \
    defined(STM32H7R3xx)  || \
    defined(STM32H7R7xx)  || \
    defined(STM32H7S3xx)  || \
    defined(STM32H7S7xx)
    SDMMC_DATA_PIN_SDMMC2_D6_PG13 = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 6   , SDMMC_PERIPH_2  , GPIO_PORT_G  , GPIO_PIN_ID_13 , GPIO_ALT_FUNC_10  ), /**< SDMMC2 data line 6 pin PG13 */
#endif
    SDMMC_DATA_PIN_SDMMC2_D7_PC7  = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 7   , SDMMC_PERIPH_2  , GPIO_PORT_C  , GPIO_PIN_ID_7  , GPIO_ALT_FUNC_10  ), /**< SDMMC2 data line 7 pin PC7 */
#if defined(STM32H723xx)  || \
    defined(STM32H725xx)  || \
    defined(STM32H730xx)  || \
    defined(STM32H730xxQ) || \
    defined(STM32H733xx)  || \
    defined(STM32H735xx)  || \
    defined(STM32H7A3xx)  || \
    defined(STM32H7A3xxQ) || \
    defined(STM32H7B0xx)  || \
    defined(STM32H7B0xxQ) || \
    defined(STM32H7B3xx)  || \
    defined(STM32H7B3xxQ) || \
    defined(STM32H7R3xx)  || \
    defined(STM32H7R7xx)  || \
    defined(STM32H7S3xx)  || \
    defined(STM32H7S7xx)
    SDMMC_DATA_PIN_SDMMC2_D7_PG14 = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 7   , SDMMC_PERIPH_2  , GPIO_PORT_G  , GPIO_PIN_ID_14 , GPIO_ALT_FUNC_10  ), /**< SDMMC2 data line 7 pin PG14 */
#endif
    SDMMC_DATA_PIN_UNUSED         = SDMMC_DATA_PIN_BIT_MASK_ENCODE( 0xFu, SDMMC_PERIPH_CNT, GPIO_PORT_CNT, GPIO_PIN_ID_CNT, GPIO_ALT_FUNC_CNT )  /**< Unused */
}   sdmmc_DataPin_t;


/**
 * \brief List of direction (voltage-level translator) pins of SDMMC1 (CDIR / D0DIR / D123DIR,
 *        STM32CubeMX database). SDMMC2 has no such signal in the database on any classic
 *        STM32H7 line nor on STM32H7R / STM32H7S; every item below exists on all 16 classic
 *        STM32H7 lines of this branch and on STM32H7R / STM32H7S with the same alternate function.
 */
typedef enum
{
    SDMMC_DIR_PIN_SDMMC1_CDIR_PB9    = SDMMC_DIR_PIN_BIT_MASK_ENCODE( 0 , SDMMC_PERIPH_1  , GPIO_PORT_B  , GPIO_PIN_ID_9  , GPIO_ALT_FUNC_7   ), /**< SDMMC1 CDIR pin PB9 */
    SDMMC_DIR_PIN_SDMMC1_D0DIR_PC6   = SDMMC_DIR_PIN_BIT_MASK_ENCODE( 1 , SDMMC_PERIPH_1  , GPIO_PORT_C  , GPIO_PIN_ID_6  , GPIO_ALT_FUNC_8   ), /**< SDMMC1 D0DIR pin PC6 */
    SDMMC_DIR_PIN_SDMMC1_D123DIR_PC7 = SDMMC_DIR_PIN_BIT_MASK_ENCODE( 2 , SDMMC_PERIPH_1  , GPIO_PORT_C  , GPIO_PIN_ID_7  , GPIO_ALT_FUNC_8   ), /**< SDMMC1 D123DIR pin PC7 */
    SDMMC_DIR_PIN_UNUSED             = SDMMC_DIR_PIN_BIT_MASK_ENCODE( 3u, SDMMC_PERIPH_CNT, GPIO_PORT_CNT, GPIO_PIN_ID_CNT, GPIO_ALT_FUNC_CNT )  /**< Unused */
}   sdmmc_DirPin_t;

#endif /* SDMMC_SDMMC_PINS_H */
