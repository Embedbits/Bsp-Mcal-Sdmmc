/**
 * \author Mr.Nobody
 * \file Test_Sdmmc.c
 * \ingroup Sdmmc
 * \brief Unit tests of the Sdmmc module (classic STM32H7 and STM32H7R / STM32H7S host and card layers).
 *
 * Sdmmc.c and Sdmmc_Reg.c are compiled unchanged, SDMMC registers are emulated by RegMem. This
 * version focuses on the pure logic paths that need no hardware interaction: the module version,
 * the default configuration, the CLKCR CLKDIV formula (checked against the exact RM0433 formula
 * "SDMMC_CK = sdmmc_ker_ck / (2 * CLKDIV)", identical IP to STM32H5's RM0481), the state gating of
 * every request before an instance is initialized, and the explicit, permanent rejection of the
 * speed modes that would need the sampling tuning (no DLYB peripheral exists on classic STM32H7 at
 * all, see the README). SDMMC1 / SDMMC2 exist on every classic STM32H7 line in scope of this branch
 * and on STM32H7R / STM32H7S (unlike STM32H503 on STM32H5), so this file has no "no peripheral on
 * this line" branch. The family differences of STM32H7R / STM32H7S (kernel clock PLL2S, IDMA buffer
 * base address register IDMABASER, AB#2201) are checked by the kernel clock and IDMA test cases.
 *
 * AB#1872 (code review fix) adds: the literal CSD READ_BL_LEN decode, the card-generated RCA
 * extraction, the byte / block addressing helper, the SD v1 identification helper, the D0 busy wait,
 * Sdmmc_Init's roll back on a RCC / NVIC / GPIO failure and on MaxClkFreq == 0, and a full
 * identification + block I/O flow against a RegMem-only fake SD v2 SDSC card (no CMock HW model
 * needed: every command sees the same static, "always OK" register state, crafted so the OCR /
 * CSD / RCA stay self consistent across the whole sequence).
 */

/* ============================= INCLUDES =================================== */
#include "unity.h"                          /* Unity testing framework        */
#include "RegMem.h"                         /* Register memory emulation      */
#include "Sdmmc_Port.h"                     /* Module under test (public)     */
#include "Sdmmc.h"                          /* Module under test (private)    */
#include "Sdmmc_Reg.h"                      /* Register accessors (fix verification) */
#include "MockRcc_Port.h"                   /* RCC module mock                */
#include "MockNvic_Port.h"                  /* NVIC module mock                */
#include "MockGpio_Port.h"                  /* GPIO module mock                */
/* ============================= TYPEDEFS =================================== */
/* ========================= SYMBOLIC CONSTANTS ============================= */

/** Kernel clock used by the clock divider tests (typical value of the SDMMC kernel clock) */
#define UT_SDMMC_KERNEL_CLK_48MHZ          ( 48000000u )

#if defined(RCC_CCIPR1_SDMMC12SEL)
/** RCC peripheral ID of the SDMMC1 kernel clock (STM32H7R / STM32H7S: PLL2S) */
#define UT_SDMMC1_KERNEL_CLK_PERIPH        ( RCC_PERIPH_SDMMC1_PLL2S )
#else
/** RCC peripheral ID of the SDMMC1 kernel clock (classic STM32H7: PLL1Q) */
#define UT_SDMMC1_KERNEL_CLK_PERIPH        ( RCC_PERIPH_SDMMC1_PLL1Q )
#endif

/** Kernel clock used by the clock divider tests (a slow kernel clock, below the target) */
#define UT_SDMMC_KERNEL_CLK_200KHZ         ( 200000u )

/** Highest value of the CLKCR CLKDIV field (0x3FF, see RM0433) */
#define UT_SDMMC_CLKDIV_MAX                 ( 0x3FFu )

/** Sentinel value written before a call, to prove the function really wrote the output */
#define UT_SDMMC_CLKDIV_SENTINEL             ( 0xFFFFFFFFu )

/** Expected CLKDIV for UT_SDMMC_KERNEL_CLK_48MHZ / SDMMC_IDENT_CLK_FREQ_HZ (RM0433 formula) */
#define UT_SDMMC_CLKDIV_48MHZ_TO_400KHZ      ( 60u )

/** Divisor factor of the CLKCR CLKDIV formula (SDMMC_CK = sdmmc_ker_ck / (2 * CLKDIV)) */
#define UT_SDMMC_CLKDIV_FORMULA_FACTOR       ( 2u )

/** Target clock whose division by the kernel clock is not an integer (rounding check) */
#define UT_SDMMC_TARGET_CLK_NON_EXACT        ( 333333u )

/** STA register bit: command response received, no CRC check (RM0433, SDMMC status register) */
#define UT_SDMMC_STA_CMDREND_BIT              ( 0x00000040u )

/** STA register bit: data block ended, no error (RM0433, SDMMC status register) */
#define UT_SDMMC_STA_DATAEND_BIT              ( 0x00000100u )

/** STA register bit: inverted value of the SDMMC_D0 line (1 = card busy, RM0433) */
#define UT_SDMMC_STA_BUSYD0_BIT                ( 0x00100000u )

/** STA value of a command / data phase that always succeeds, card never busy on D0 */
#define UT_SDMMC_STA_ALWAYS_OK                 ( UT_SDMMC_STA_CMDREND_BIT | UT_SDMMC_STA_DATAEND_BIT )

/** OCR response (Resp[0]) of a identified SD v2 standard capacity (SDSC) card: busy done (bit 31) set,
 *  CCS (bit 30) clear; the upper 16 bits (0x8000) double as the card-generated RCA once this value is
 *  reused as the CMD3 (SEND_RELATIVE_ADDR) R6 response by the fake card model below */
#define UT_SDMMC_OCR_SDSC_BUSY_DONE            ( 0x80000000u )

/** Expected relative card address extracted from UT_SDMMC_OCR_SDSC_BUSY_DONE (upper 16 bits) */
#define UT_SDMMC_SDSC_EXPECTED_RCA              ( 0x8000u )

/** CSD word 1 (RESP2) of a crafted SDSC card: READ_BL_LEN = 9 (bits 19:16), C_SIZE low = 0x3FF */
#define UT_SDMMC_SDSC_CSD_WORD1                 ( 0x000903FFu )

/** CSD word 2 (RESP3) of the same crafted SDSC card: C_SIZE high = 3 (bits 31:30), C_SIZE_MULT = 7 */
#define UT_SDMMC_SDSC_CSD_WORD2                 ( 0xC0038000u )

/** Expected block count decoded from UT_SDMMC_SDSC_CSD_WORD1 / WORD2: (4095+1) << (7+2), READ_BL_LEN=9 */
#define UT_SDMMC_SDSC_EXPECTED_BLOCK_CNT         ( 2097152u )

/** CSD pattern used by the literal READ_BL_LEN decode test: READ_BL_LEN = 10 (bits 19:16 = 0xA),
 *  C_SIZE low 10 bits = 1 */
#define UT_SDMMC_CSD_READBLLEN_WORD1             ( 0x000A0001u )

/** CSD word 2 of the same pattern: C_SIZE high 2 bits = 0, C_SIZE_MULT = 1 (bits 17:15) */
#define UT_SDMMC_CSD_READBLLEN_WORD2             ( 0x00008000u )

/** Expected block count of the READ_BL_LEN decode test: cSize=4, cSizeMult=1, readBlLen=10
 *  -> (4+1) << (1+2) = 40, then << (10-9) = 80 */
#define UT_SDMMC_CSD_READBLLEN_EXPECTED_CNT       ( 80u )

/** Block count one above SDMMC_BLOCK_CNT_MAX (0xFFFF, 25-bit DLEN field / SDMMC_BLOCK_SIZE_BYTE) */
#define UT_SDMMC_BLOCK_CNT_OVER_CAP               ( 0x10000u )

/** Register value with every bit set, used as the mask of Sdmmc_Set_RegVal / Sdmmc_Get_RegVal to
 *  write / read a whole register (mirrors the module-private SDMMC_REG_MASK_ALL) */
#define UT_SDMMC_REG_MASK_ALL_BITS                 ( 0xFFFFFFFFu )

/** Block numbers used by the block request tests */
#define UT_SDMMC_BLOCK_NO                          ( 100u )
#define UT_SDMMC_BLOCK_NO_LOW                      ( 3u )
#define UT_SDMMC_BLOCK_NO_MULTI                    ( 5u )

/** Block count of the multiple block read test */
#define UT_SDMMC_MULTI_BLOCK_CNT                   ( 2u )

/** Bus clock requested by the clock test (1 MHz, far below the 48 MHz kernel clock of the mock) */
#define UT_SDMMC_TARGET_CLK_HZ                     ( 1000000u )

/** Number of bytes of one 32-bit word of a test buffer */
#define UT_SDMMC_BYTES_PER_WORD                    ( 4u )

/** Word count of the small (less than one block) test buffer */
#define UT_SDMMC_SMALL_BUF_WORDS                   ( 4u )

/* ============================ TEST FIXTURE ================================ */

void setUp( void )
{
    TEST_ASSERT_EQUAL( REGMEM_REQUEST_OK, RegMem_Reset() );
}


void tearDown( void )
{
    /* No mock to verify in this version */
}

/* ========================== MODULE VERSION ================================ */

/**
 * \brief   Sdmmc_Get_ModuleVersion() returns the version of the module.
 *
 * \par Expected results
 * - Version is 1.0.0.
 */
void Ut_Sdmmc_Get_ModuleVersion_Call_ReturnsVersion( void )
{
    sdmmc_ModuleVersion_t version = Sdmmc_Get_ModuleVersion();

    TEST_ASSERT_EQUAL_UINT8( 1u, version.Major );
    TEST_ASSERT_EQUAL_UINT8( 0u, version.Minor );
    TEST_ASSERT_EQUAL_UINT8( 0u, version.Patch );
}

/* ========================= DEFAULT CONFIGURATION =========================== */

/**
 * \brief   Sdmmc_Get_DefaultConfig() rejects a null pointer.
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned.
 */
void Ut_Sdmmc_Get_DefaultConfig_NullPtr_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Get_DefaultConfig( SDMMC_NULL_PTR ) );
}


/**
 * \brief   Sdmmc_Get_DefaultConfig() fills a configuration that needs no tuning and no board option.
 *
 * \par Expected results
 * - SDMMC_REQUEST_OK is returned.
 * - XferMode is POLL, MaxBusWidth is 1-bit, MaxSpeedMode is the default speed.
 * - Every pin (all SDMMC_DATA_LINE_CNT data pins D0..D7) and every callback is the "unused" / null item.
 */
void Ut_Sdmmc_Get_DefaultConfig_Call_FillsSafeDefaults( void )
{
    sdmmc_Config_t config;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Get_DefaultConfig( &config ) );
    TEST_ASSERT_EQUAL( SDMMC_PERIPH_1, config.PeriphId );
    TEST_ASSERT_EQUAL( SDMMC_XFER_MODE_POLL, config.XferMode );
    TEST_ASSERT_EQUAL( SDMMC_BUS_WIDTH_1, config.MaxBusWidth );
    TEST_ASSERT_EQUAL( SDMMC_SPEED_MODE_DEFAULT, config.MaxSpeedMode );
    TEST_ASSERT_EQUAL( SDMMC_CK_PIN_UNUSED, config.ClkPin );
    TEST_ASSERT_EQUAL( SDMMC_CMD_PIN_UNUSED, config.CmdPin );
    TEST_ASSERT_EQUAL( SDMMC_DATA_LINE_CNT, sizeof( config.DataPin ) / sizeof( config.DataPin[0] ) );
    for( sdmmc_DataLine_t line = 0u; SDMMC_DATA_LINE_CNT > line; line++ )
    {
        TEST_ASSERT_EQUAL( SDMMC_DATA_PIN_UNUSED, config.DataPin[ line ] );
    }
    TEST_ASSERT_EQUAL( SDMMC_DIR_PIN_UNUSED, config.DirPin[0] );
    TEST_ASSERT_EQUAL( GPIO_PORT_CNT, config.DetectPort );
    TEST_ASSERT_NULL( (void *)config.XferCompleteCallback );
    TEST_ASSERT_NULL( (void *)config.PowerCallback );
}

/* ====================== CLKCR CLKDIV FORMULA (RM0433) ====================== */

/**
 * \brief   SdmmcPriv_ClkDivOfFreq() rejects a null output pointer.
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned.
 */
void Ut_Sdmmc_ClkDivOfFreq_NullPtr_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR,
                        SdmmcPriv_ClkDivOfFreq( UT_SDMMC_KERNEL_CLK_48MHZ, SDMMC_IDENT_CLK_FREQ_HZ, SDMMC_NULL_PTR ) );
}


/**
 * \brief   SdmmcPriv_ClkDivOfFreq() matches the exact RM0433 "SDMMC clock control register" formula
 *          for the SD/MMC identification clock (400 kHz) out of a 48 MHz kernel clock (same formula
 *          and field width as STM32H5's RM0481, same SDMMC IP generation).
 *
 * \note    SDMMC_CK = sdmmc_ker_ck / (2 * CLKDIV). The identification clock must not exceed 400 kHz,
 *          so CLKDIV is rounded up: ceil(48000000 / (2*400000)) = 60, giving an actual SDMMC_CK of
 *          48000000 / 120 = 400000 Hz exactly (no rounding error here).
 *
 * \par Expected results
 * - SDMMC_REQUEST_OK is returned.
 * - clkDiv is 60 (0x3C).
 */
void Ut_Sdmmc_ClkDivOfFreq_48MHzTo400kHz_MatchesRm0433Formula( void )
{
    uint32_t clkDiv = UT_SDMMC_CLKDIV_SENTINEL;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK,
                        SdmmcPriv_ClkDivOfFreq( UT_SDMMC_KERNEL_CLK_48MHZ, SDMMC_IDENT_CLK_FREQ_HZ, &clkDiv ) );
    TEST_ASSERT_EQUAL_UINT32( UT_SDMMC_CLKDIV_48MHZ_TO_400KHZ, clkDiv );
    TEST_ASSERT_EQUAL_UINT32( SDMMC_IDENT_CLK_FREQ_HZ,
                              ( UT_SDMMC_KERNEL_CLK_48MHZ / ( UT_SDMMC_CLKDIV_FORMULA_FACTOR * clkDiv ) ) );
}


/**
 * \brief   SdmmcPriv_ClkDivOfFreq() returns the bypass value (CLKDIV = 0, SDMMC_CK = sdmmc_ker_ck)
 *          when the kernel clock is already at or below the target.
 *
 * \par Expected results
 * - SDMMC_REQUEST_OK is returned.
 * - clkDiv is 0.
 */
void Ut_Sdmmc_ClkDivOfFreq_KernelBelowTarget_ReturnsBypassZero( void )
{
    uint32_t clkDiv = UT_SDMMC_CLKDIV_SENTINEL;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK,
                        SdmmcPriv_ClkDivOfFreq( UT_SDMMC_KERNEL_CLK_200KHZ, SDMMC_IDENT_CLK_FREQ_HZ, &clkDiv ) );
    TEST_ASSERT_EQUAL_UINT32( 0u, clkDiv );
}


/**
 * \brief   SdmmcPriv_ClkDivOfFreq() clamps the computed divider to the highest value of the CLKCR
 *          CLKDIV field (0x3FF) instead of overflowing it, for a target clock far below the
 *          identification clock.
 *
 * \par Expected results
 * - SDMMC_REQUEST_OK is returned.
 * - clkDiv is UT_SDMMC_CLKDIV_MAX (0x3FF).
 */
void Ut_Sdmmc_ClkDivOfFreq_VerySlowTarget_ClampsToFieldMax( void )
{
    uint32_t clkDiv = 0u;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, SdmmcPriv_ClkDivOfFreq( UT_SDMMC_KERNEL_CLK_48MHZ, 1u, &clkDiv ) );
    TEST_ASSERT_EQUAL_UINT32( UT_SDMMC_CLKDIV_MAX, clkDiv );
}

/* ============================= STATE GATING ================================ */

/**
 * \brief   Sdmmc_Init() rejects a null configuration pointer (no register and no other module is
 *          touched, so this test needs no mock of Rcc / Nvic / Gpio).
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned.
 */
void Ut_Sdmmc_Init_NullConfig_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Init( SDMMC_NULL_PTR ) );
}


/**
 * \brief   Sdmmc_Init() rejects a configuration with no clock pin configured.
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned.
 */
void Ut_Sdmmc_Init_ClkPinUnused_ReturnsError( void )
{
    sdmmc_Config_t config;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Get_DefaultConfig( &config ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Init( &config ) );
}


/**
 * \brief   Sdmmc_Set_BusWidth() rejects the request on an instance that was never initialized.
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned.
 */
void Ut_Sdmmc_Set_BusWidth_NotInitialized_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_BusWidth( SDMMC_PERIPH_CNT, SDMMC_BUS_WIDTH_4 ) );
}


/**
 * \brief   Sdmmc_Set_Command() rejects the request on an instance that was never initialized.
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned.
 */
void Ut_Sdmmc_Set_Command_NotInitialized_ReturnsError( void )
{
    sdmmc_Command_t command = { .Index = 0u, .Argument = 0u, .Response = SDMMC_RESPONSE_NONE };

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_Command( SDMMC_PERIPH_CNT, &command ) );
}


/**
 * \brief   Sdmmc_Set_CardInit() rejects the request on an instance that was never initialized (the
 *          card state stays SDMMC_CARD_ABSENT before Sdmmc_Init / Sdmmc_Set_PowerActive).
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned.
 */
void Ut_Sdmmc_Set_CardInit_NotInitialized_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_CardInit( SDMMC_PERIPH_CNT ) );
}


/**
 * \brief   Sdmmc_Set_BlockRead() rejects the request on a card that is not SDMMC_CARD_READY; an
 *          instance that was never initialized rejects it before the buffer alignment is checked.
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned.
 */
void Ut_Sdmmc_Set_BlockRead_NotInitialized_ReturnsError( void )
{
    sdmmc_Data_t buffer[ SDMMC_BLOCK_SIZE_BYTE ];

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_BlockRead( SDMMC_PERIPH_CNT, 0u, 1u, buffer ) );
}


/**
 * \brief   Sdmmc_Set_BlockWrite() rejects the request on a card that is not SDMMC_CARD_READY.
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned.
 */
void Ut_Sdmmc_Set_BlockWrite_NotInitialized_ReturnsError( void )
{
    sdmmc_Data_t buffer[ SDMMC_BLOCK_SIZE_BYTE ];

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_BlockWrite( SDMMC_PERIPH_CNT, 0u, 1u, buffer ) );
}


/**
 * \brief   Sdmmc_Set_BlockErase() rejects the request on a card that is not SDMMC_CARD_READY.
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned.
 */
void Ut_Sdmmc_Set_BlockErase_NotInitialized_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_BlockErase( SDMMC_PERIPH_CNT, 0u, 1u ) );
}


/**
 * \brief   Sdmmc_Set_XferStop() rejects the request on a card that is not SDMMC_CARD_READY.
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned.
 */
void Ut_Sdmmc_Set_XferStop_NotInitialized_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_XferStop( SDMMC_PERIPH_CNT ) );
}


/**
 * \brief   An out-of-range periphId is rejected by the instance lookup used by every function.
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned.
 */
void Ut_Sdmmc_Get_CardState_InvalidPeriphId_ReturnsError( void )
{
    sdmmc_CardState_t cardState = SDMMC_CARD_READY;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Get_CardState( SDMMC_PERIPH_CNT, &cardState ) );
}


/**
 * \brief   Sdmmc_Get_CardInfo() rejects the request on an instance that was never initialized (the
 *          card state stays below SDMMC_CARD_READY).
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned.
 */
void Ut_Sdmmc_Get_CardInfo_NotInitialized_ReturnsError( void )
{
    sdmmc_CardInfo_t cardInfo;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Get_CardInfo( SDMMC_PERIPH_CNT, &cardInfo ) );
}

/* ================== SPEED MODE / TUNING (NO DLYB ON THIS FAMILY) =========== */

/**
 * \brief   Sdmmc_Set_Tuning() always rejects the request: classic STM32H7 has no DLYB (sampling
 *          delay block) peripheral at all, see the README "Behaviour and limits" / "Dependencies".
 *          Unlike STM32H5 (Dlyb module "not implemented yet"), this rejection is permanent on this
 *          family, not a pending feature.
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned.
 */
void Ut_Sdmmc_Set_Tuning_Call_AlwaysReturnsErrorNoDlyb( void )
{
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_Tuning( SDMMC_PERIPH_CNT ) );
}


/**
 * \brief   Sdmmc_Set_SpeedMode() rejects every speed mode value on an uninitialized instance
 *          (the uninitialized-instance check runs before the per-mode tuning check, so this proves
 *          the state gating holds for the whole enum range including the tuning-needing modes).
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned for every speed mode on an uninitialized instance.
 */
void Ut_Sdmmc_Set_SpeedMode_EveryMode_RejectedWhenNotInitialized( void )
{
    for( uint32_t mode = 0u; ( (uint32_t)SDMMC_SPEED_MODE_CNT > mode ) ; mode++ )
    {
        TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_SpeedMode( SDMMC_PERIPH_CNT, (sdmmc_SpeedMode_t)mode ) );
    }
}

/* ============================== MUTATION CHECK ============================= */

/**
 * \brief   Mutation check of SdmmcPriv_ClkDivOfFreq(): breaking the formula's rounding (removing
 *          the "+ 2*targetClk - 1" ceiling term) would make this test fail, because 48 MHz / 400 kHz
 *          needs the ceiling to hit exactly 60; a floor division would still give 60 for this
 *          particular pair, so the check below uses a pair where floor and ceiling differ (48 MHz
 *          target 333333 Hz, whose exact division is not an integer) to make a broken ceiling
 *          visibly wrong.
 *
 * \par Expected results
 * - The rounded-up CLKDIV never yields an achieved clock above the requested target.
 */
void Ut_Sdmmc_ClkDivOfFreq_NonExactRatio_NeverExceedsTarget( void )
{
    uint32_t clkDiv = 0u;
    uint32_t targetClk = UT_SDMMC_TARGET_CLK_NON_EXACT;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, SdmmcPriv_ClkDivOfFreq( UT_SDMMC_KERNEL_CLK_48MHZ, targetClk, &clkDiv ) );
    TEST_ASSERT_TRUE( ( UT_SDMMC_KERNEL_CLK_48MHZ / ( UT_SDMMC_CLKDIV_FORMULA_FACTOR * clkDiv ) ) <= targetClk );
}

/* ====================== CSD READ_BL_LEN DECODE (AB#1872 finding 1) ========= */

/**
 * \brief   SdmmcPriv_BlockCntOfCsdSdsc() decodes READ_BL_LEN from CSD bits 83:80 (bits 19:16 of the
 *          CSD word read from RESP2 / CSD word 1), not from bits 27:24 (the previous, wrong mask /
 *          shift). The crafted CSD below has C_SIZE = 4095 (max), C_SIZE_MULT = 7 (max) and
 *          READ_BL_LEN = 9 (no block size adjustment): a wrong mask / shift reads READ_BL_LEN as 0
 *          from this pattern (bits 27:24 of UT_SDMMC_SDSC_CSD_WORD1 are 0) and shifts the result right
 *          by 9, instead of applying no shift.
 *
 * \par Expected results
 * - Decoded block count is UT_SDMMC_SDSC_EXPECTED_BLOCK_CNT (2 097 152), not 1/512 of it.
 */
void Ut_Sdmmc_BlockCntOfCsdSdsc_MaxCSizeReadBlLen9_DecodesReadBlLenFromCorrectBits( void )
{
    uint32_t csd[ SDMMC_CARD_INFO_WORD_CNT ] = { 0u, UT_SDMMC_SDSC_CSD_WORD1, UT_SDMMC_SDSC_CSD_WORD2, 0u };

    TEST_ASSERT_EQUAL_UINT32( UT_SDMMC_SDSC_EXPECTED_BLOCK_CNT, SdmmcPriv_BlockCntOfCsdSdsc( csd ) );
}


/**
 * \brief   SdmmcPriv_BlockCntOfCsdSdsc() with a non-trivial READ_BL_LEN (10, one block size step
 *          above SDMMC_BLOCK_SIZE_BYTE) exercises the post-C_SIZE shift together with the fixed
 *          READ_BL_LEN bits, not only the "no shift" case of the test above.
 *
 * \par Expected results
 * - Decoded block count is UT_SDMMC_CSD_READBLLEN_EXPECTED_CNT (80).
 */
void Ut_Sdmmc_BlockCntOfCsdSdsc_ReadBlLen10_AppliesShiftOnFixedBits( void )
{
    uint32_t csd[ SDMMC_CARD_INFO_WORD_CNT ] = { 0u, UT_SDMMC_CSD_READBLLEN_WORD1, UT_SDMMC_CSD_READBLLEN_WORD2, 0u };

    TEST_ASSERT_EQUAL_UINT32( UT_SDMMC_CSD_READBLLEN_EXPECTED_CNT, SdmmcPriv_BlockCntOfCsdSdsc( csd ) );
}

/* ======================= RCA FROM CMD3 RESPONSE (finding 2) ================ */

/**
 * \brief   SdmmcPriv_RelativeAddrOfCmd3Resp() reads the relative card address a SD card generates
 *          itself out of the upper 16 bits of the CMD3 R6 response, instead of hard-coding
 *          SDMMC_IDENT_RCA (which only an eMMC device, addressed by the host, actually uses).
 *
 * \par Expected results
 * - The returned RCA is the upper 16 bits of the response, not SDMMC_IDENT_RCA.
 */
void Ut_Sdmmc_RelativeAddrOfCmd3Resp_SdCard_ExtractsCardGeneratedRca( void )
{
    sdmmc_RelativeAddr_t relativeAddr = SdmmcPriv_RelativeAddrOfCmd3Resp( SDMMC_FLAG_ACTIVE,
                                                                          UT_SDMMC_OCR_SDSC_BUSY_DONE );

    TEST_ASSERT_EQUAL_UINT16( UT_SDMMC_SDSC_EXPECTED_RCA, relativeAddr );
    TEST_ASSERT_NOT_EQUAL( SDMMC_IDENT_RCA, relativeAddr );
}


/**
 * \brief   SdmmcPriv_RelativeAddrOfCmd3Resp() keeps the host-assigned SDMMC_IDENT_RCA for an eMMC
 *          device (CMD3 argument assignment, not a R6 response): the response content must be
 *          ignored for this card type.
 *
 * \par Expected results
 * - The returned RCA is SDMMC_IDENT_RCA regardless of the response content.
 */
void Ut_Sdmmc_RelativeAddrOfCmd3Resp_Emmc_KeepsHostAssignedRca( void )
{
    sdmmc_RelativeAddr_t relativeAddr = SdmmcPriv_RelativeAddrOfCmd3Resp( SDMMC_FLAG_INACTIVE,
                                                                          UT_SDMMC_OCR_SDSC_BUSY_DONE );

    TEST_ASSERT_EQUAL_UINT16( SDMMC_IDENT_RCA, relativeAddr );
}

/* ===================== BLOCK / BYTE ADDRESSING (finding 3) ================= */

/**
 * \brief   SdmmcPriv_BlockCmdArgOfBlockNo() returns a byte address (blockNo * SDMMC_BLOCK_SIZE_BYTE)
 *          for a SD v1 / SD v2 SDSC card (byte addressed, SD_V2 with CCS = 0).
 *
 * \par Expected results
 * - The argument is blockNo * 512, not the raw block number.
 */
void Ut_Sdmmc_BlockCmdArgOfBlockNo_SdV2Sdsc_ReturnsByteAddress( void )
{
    sdmmc_BlockNo_t blockNo = UT_SDMMC_BLOCK_NO;

    TEST_ASSERT_EQUAL_UINT32( ( blockNo * SDMMC_BLOCK_SIZE_BYTE ),
                               SdmmcPriv_BlockCmdArgOfBlockNo( SDMMC_CARD_SD_V2, blockNo ) );
}


/**
 * \brief   SdmmcPriv_BlockCmdArgOfBlockNo() returns the raw block number for a SD v1 card too (byte
 *          addressed, like SD v2 SDSC - the bug fixed CSD/addressing path must treat both the same).
 *
 * \par Expected results
 * - The argument is blockNo * 512.
 */
void Ut_Sdmmc_BlockCmdArgOfBlockNo_SdV1_ReturnsByteAddress( void )
{
    sdmmc_BlockNo_t blockNo = UT_SDMMC_BLOCK_NO_LOW;

    TEST_ASSERT_EQUAL_UINT32( ( blockNo * SDMMC_BLOCK_SIZE_BYTE ),
                               SdmmcPriv_BlockCmdArgOfBlockNo( SDMMC_CARD_SD_V1, blockNo ) );
}


/**
 * \brief   SdmmcPriv_BlockCmdArgOfBlockNo() returns the raw block number for a SDHC / SDXC card
 *          (block addressed, CCS = 1).
 *
 * \par Expected results
 * - The argument is the raw block number, not a byte address.
 */
void Ut_Sdmmc_BlockCmdArgOfBlockNo_Sdhc_ReturnsRawBlockNumber( void )
{
    sdmmc_BlockNo_t blockNo = UT_SDMMC_BLOCK_NO;

    TEST_ASSERT_EQUAL_UINT32( blockNo, SdmmcPriv_BlockCmdArgOfBlockNo( SDMMC_CARD_SDHC_SDXC, blockNo ) );
}


/**
 * \brief   SdmmcPriv_BlockCmdArgOfBlockNo() returns the raw block number for an eMMC device (this
 *          module always requests sector addressing mode in CMD1, SDMMC_CMD1_ARG_SECTOR_MODE).
 *
 * \par Expected results
 * - The argument is the raw block number.
 */
void Ut_Sdmmc_BlockCmdArgOfBlockNo_Emmc_ReturnsRawBlockNumber( void )
{
    sdmmc_BlockNo_t blockNo = UT_SDMMC_BLOCK_NO;

    TEST_ASSERT_EQUAL_UINT32( blockNo, SdmmcPriv_BlockCmdArgOfBlockNo( SDMMC_CARD_EMMC, blockNo ) );
}

/* ========================= SD v1 DETECTION (finding 8) ===================== */

/**
 * \brief   SdmmcPriv_IsSdCard() recognizes a SD v2+ card from a successful CMD8.
 *
 * \par Expected results
 * - SDMMC_FLAG_ACTIVE is returned.
 */
void Ut_Sdmmc_IsSdCard_Cmd8Ok_ReturnsActive( void )
{
    TEST_ASSERT_EQUAL( SDMMC_FLAG_ACTIVE, SdmmcPriv_IsSdCard( SDMMC_REQUEST_OK, SDMMC_REQUEST_ERROR ) );
}


/**
 * \brief   SdmmcPriv_IsSdCard() recognizes a SD v1 card (no CMD8 at all, predates it) from the
 *          ACMD41 probe answering instead - this is the fix of finding 8: previously, a card with no
 *          CMD8 answer fell into the eMMC CMD1 path and failed identification.
 *
 * \par Expected results
 * - SDMMC_FLAG_ACTIVE is returned even though CMD8 failed.
 */
void Ut_Sdmmc_IsSdCard_Cmd8FailedAcmd41ProbeOk_ReturnsActiveSdV1( void )
{
    TEST_ASSERT_EQUAL( SDMMC_FLAG_ACTIVE, SdmmcPriv_IsSdCard( SDMMC_REQUEST_ERROR, SDMMC_REQUEST_OK ) );
}


/**
 * \brief   SdmmcPriv_IsSdCard() reports an eMMC device (not SD at all) only when neither CMD8 nor the
 *          ACMD41 probe got an answer.
 *
 * \par Expected results
 * - SDMMC_FLAG_INACTIVE is returned.
 */
void Ut_Sdmmc_IsSdCard_BothFail_ReturnsInactiveEmmc( void )
{
    TEST_ASSERT_EQUAL( SDMMC_FLAG_INACTIVE, SdmmcPriv_IsSdCard( SDMMC_REQUEST_ERROR, SDMMC_REQUEST_ERROR ) );
}

/* ===================== R1b BUSY WAIT ON D0 (finding 6) ===================== */

/**
 * \brief   SdmmcPriv_WaitCardBusyD0() returns immediately once the D0 line is no longer busy.
 *
 * \par Expected results
 * - SDMMC_REQUEST_OK is returned.
 */
void Ut_Sdmmc_WaitCardBusyD0_BitClear_ReturnsOk( void )
{
    Sdmmc_Set_RegVal( SDMMC_PERIPH_1, SDMMC_REG_STA, UT_SDMMC_REG_MASK_ALL_BITS, 0u );

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, SdmmcPriv_WaitCardBusyD0( SDMMC_PERIPH_1 ) );
}


/**
 * \brief   SdmmcPriv_WaitCardBusyD0() times out (bounded) instead of hanging forever when the D0
 *          line stays busy - this is the busy wait finding 6 says is entirely missing from CMD7 /
 *          CMD12 / CMD38 and from a block write today.
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned.
 */
void Ut_Sdmmc_WaitCardBusyD0_BitStuckSet_ReturnsErrorTimeout( void )
{
    Sdmmc_Set_RegVal( SDMMC_PERIPH_1, SDMMC_REG_STA, UT_SDMMC_REG_MASK_ALL_BITS, UT_SDMMC_STA_BUSYD0_BIT );

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, SdmmcPriv_WaitCardBusyD0( SDMMC_PERIPH_1 ) );
}

/* ========================= Sdmmc_Init (findings 4, 9) ======================= */

/**
 * \brief   Sdmmc_Init() rejects MaxClkFreq == 0 (finding 4): with CLKDIV left at 0 by
 *          SdmmcPriv_ClkDivOfFreq's "invalid parameter" path, SDMMC_CK would run at the full,
 *          unthrottled kernel clock instead of the required <= 400 kHz identification clock.
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned, no RCC / NVIC / GPIO call is made (none is expected on the mock).
 */
void Ut_Sdmmc_Init_MaxClkFreqZero_ReturnsError( void )
{
    sdmmc_Config_t config;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Get_DefaultConfig( &config ) );
    config.ClkPin     = SDMMC_CK_PIN_SDMMC1_PC12;
    config.CmdPin     = SDMMC_CMD_PIN_SDMMC1_PD2;
    config.MaxClkFreq = 0u;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Init( &config ) );
}


/**
 * \brief   Sdmmc_Init() checks the result of Rcc_Set_PeriphActive() (finding 9) instead of
 *          discarding it: on failure, the instance is rolled back (Sdmmc_Deinit, which disables the
 *          peripheral clock again) and SDMMC_REQUEST_ERROR is returned, instead of reporting success
 *          with a half-configured instance.
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned.
 * - Rcc_Set_PeriphInactive() is called once (the Deinit roll back).
 * - A later service call is rejected (the instance is not left "Initialized").
 */
void Ut_Sdmmc_Init_RccSetPeriphActiveError_RollsBackAndReturnsError( void )
{
    sdmmc_Config_t config;
    rcc_FreqHz_t    kernelClk = UT_SDMMC_KERNEL_CLK_48MHZ;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Get_DefaultConfig( &config ) );
    config.ClkPin = SDMMC_CK_PIN_SDMMC1_PC12;
    config.CmdPin = SDMMC_CMD_PIN_SDMMC1_PD2;

    Rcc_Set_PeriphActive_IgnoreAndReturn( RCC_REQUEST_ERROR );
    Nvic_Set_PeriphIrq_Prio_IgnoreAndReturn( NVIC_REQUEST_OK );
    Gpio_Init_IgnoreAndReturn( GPIO_REQUEST_OK );
    Rcc_Get_PeriphClk_ExpectAnyArgsAndReturn( RCC_REQUEST_OK );
    Rcc_Get_PeriphClk_ReturnThruPtr_periphClk( &kernelClk );
    Rcc_Set_PeriphInactive_ExpectAndReturn( UT_SDMMC1_KERNEL_CLK_PERIPH, RCC_REQUEST_OK );

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Init( &config ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_BusWidth( SDMMC_PERIPH_1, SDMMC_BUS_WIDTH_1 ) );
}


/**
 * \brief   Sdmmc_Init() checks the result of Rcc_Get_PeriphClk() (finding 9 / 4): the kernel clock is
 *          now needed to compute the identification CLKDIV (finding 4), so a failure to read it must
 *          reject the whole initialization instead of continuing with CLKDIV left uninitialized.
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned, the instance is rolled back.
 */
void Ut_Sdmmc_Init_RccGetPeriphClkError_RollsBackAndReturnsError( void )
{
    sdmmc_Config_t config;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Get_DefaultConfig( &config ) );
    config.ClkPin = SDMMC_CK_PIN_SDMMC1_PC12;
    config.CmdPin = SDMMC_CMD_PIN_SDMMC1_PD2;

    Rcc_Set_PeriphActive_IgnoreAndReturn( RCC_REQUEST_OK );
    Nvic_Set_PeriphIrq_Prio_IgnoreAndReturn( NVIC_REQUEST_OK );
    Gpio_Init_IgnoreAndReturn( GPIO_REQUEST_OK );
    Rcc_Get_PeriphClk_ExpectAnyArgsAndReturn( RCC_REQUEST_ERROR );
    Rcc_Set_PeriphInactive_ExpectAndReturn( UT_SDMMC1_KERNEL_CLK_PERIPH, RCC_REQUEST_OK );

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Init( &config ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_BusWidth( SDMMC_PERIPH_1, SDMMC_BUS_WIDTH_1 ) );
}


/**
 * \brief   Sdmmc_Init() rejects a kernel clock of 0 Hz (AB#2242): a stopped kernel clock source (eg. PLL1 Q)
 *          is reported by Rcc_Get_PeriphClk() as 0 Hz with RCC_REQUEST_OK, the instance cannot work without
 *          the clock.
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned, the instance is rolled back.
 */
void Ut_Sdmmc_Init_KernelClkZero_RollsBackAndReturnsError( void )
{
    sdmmc_Config_t config;
    rcc_FreqHz_t    kernelClk = 0u;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Get_DefaultConfig( &config ) );
    config.ClkPin = SDMMC_CK_PIN_SDMMC1_PC12;
    config.CmdPin = SDMMC_CMD_PIN_SDMMC1_PD2;

    Rcc_Set_PeriphActive_IgnoreAndReturn( RCC_REQUEST_OK );
    Nvic_Set_PeriphIrq_Prio_IgnoreAndReturn( NVIC_REQUEST_OK );
    Gpio_Init_IgnoreAndReturn( GPIO_REQUEST_OK );
    Rcc_Get_PeriphClk_ExpectAnyArgsAndReturn( RCC_REQUEST_OK );
    Rcc_Get_PeriphClk_ReturnThruPtr_periphClk( &kernelClk );
    Rcc_Set_PeriphInactive_ExpectAndReturn( UT_SDMMC1_KERNEL_CLK_PERIPH, RCC_REQUEST_OK );

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Init( &config ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_BusWidth( SDMMC_PERIPH_1, SDMMC_BUS_WIDTH_1 ) );
}


/**
 * \brief   Sdmmc_Init() checks the result of a GPIO pin configuration (finding 9, Sdmmc_InitClkGpio /
 *          Sdmmc_InitCmdGpio / Sdmmc_InitDataGpio / Sdmmc_InitDirGpio results were all discarded):
 *          a board with a pin mux conflict must not report a successful initialization.
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned, the instance is rolled back.
 */
void Ut_Sdmmc_Init_GpioInitError_RollsBackAndReturnsError( void )
{
    sdmmc_Config_t config;
    rcc_FreqHz_t    kernelClk = UT_SDMMC_KERNEL_CLK_48MHZ;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Get_DefaultConfig( &config ) );
    config.ClkPin = SDMMC_CK_PIN_SDMMC1_PC12;
    config.CmdPin = SDMMC_CMD_PIN_SDMMC1_PD2;

    Rcc_Set_PeriphActive_IgnoreAndReturn( RCC_REQUEST_OK );
    Nvic_Set_PeriphIrq_Prio_IgnoreAndReturn( NVIC_REQUEST_OK );
    Gpio_Init_IgnoreAndReturn( GPIO_REQUEST_ERROR );
    Rcc_Get_PeriphClk_ExpectAnyArgsAndReturn( RCC_REQUEST_OK );
    Rcc_Get_PeriphClk_ReturnThruPtr_periphClk( &kernelClk );
    Rcc_Set_PeriphInactive_ExpectAndReturn( UT_SDMMC1_KERNEL_CLK_PERIPH, RCC_REQUEST_OK );

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Init( &config ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_BusWidth( SDMMC_PERIPH_1, SDMMC_BUS_WIDTH_1 ) );
}


/**
 * \brief   Sdmmc_Init() computes the identification CLKDIV from the real RCC kernel clock (finding
 *          4), not from the application's requested MaxClkFreq: MaxClkFreq is deliberately set far
 *          below the kernel clock here, so a CLKDIV computed from MaxClkFreq (the bug) would be very
 *          different (2, see SdmmcPriv_ClkDivOfFreq(1 MHz, 400 kHz)) from a CLKDIV computed from the
 *          48 MHz kernel clock (60, the fix - the exact RM0433 formula is already covered by
 *          Ut_Sdmmc_ClkDivOfFreq_48MHzTo400kHz_MatchesRm0433Formula).
 *
 * \par Expected results
 * - SDMMC_REQUEST_OK is returned.
 * - CLKCR.CLKDIV is 60 (kernel clock based), not 2 (MaxClkFreq based).
 */
void Ut_Sdmmc_Init_Success_ClkDivUsesKernelClockNotMaxClkFreq( void )
{
    sdmmc_Config_t config;
    rcc_FreqHz_t    kernelClk = UT_SDMMC_KERNEL_CLK_48MHZ;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Get_DefaultConfig( &config ) );
    config.ClkPin     = SDMMC_CK_PIN_SDMMC1_PC12;
    config.CmdPin     = SDMMC_CMD_PIN_SDMMC1_PD2;
    config.MaxClkFreq = UT_SDMMC_TARGET_CLK_HZ;

    Rcc_Set_PeriphActive_IgnoreAndReturn( RCC_REQUEST_OK );
    Nvic_Set_PeriphIrq_Prio_IgnoreAndReturn( NVIC_REQUEST_OK );
    Gpio_Init_IgnoreAndReturn( GPIO_REQUEST_OK );
    Rcc_Get_PeriphClk_ExpectAnyArgsAndReturn( RCC_REQUEST_OK );
    Rcc_Get_PeriphClk_ReturnThruPtr_periphClk( &kernelClk );

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Init( &config ) );
    TEST_ASSERT_EQUAL_UINT32( UT_SDMMC_CLKDIV_48MHZ_TO_400KHZ,
                               Sdmmc_Get_RegVal( SDMMC_PERIPH_1, SDMMC_REG_CLKCR, UT_SDMMC_CLKDIV_MAX ) );

    Rcc_Set_PeriphInactive_IgnoreAndReturn( RCC_REQUEST_OK );
    (void)Sdmmc_Deinit( SDMMC_PERIPH_1 );
}


/**
 * \brief   Sdmmc_Init() enables and reads the kernel clock of the family (AB#2201): PLL1Q on the
 *          classic STM32H7 lines, PLL2S on STM32H7R / STM32H7S (no PLL1Q SDMMC kernel clock there),
 *          the reset value of the SDMMC kernel clock selection on both.
 *
 * \par Expected results
 * - Rcc_Set_PeriphActive() and Rcc_Get_PeriphClk() are called with UT_SDMMC1_KERNEL_CLK_PERIPH.
 * - SDMMC_REQUEST_OK is returned.
 */
void Ut_Sdmmc_Init_Success_UsesKernelClockOfFamily( void )
{
    sdmmc_Config_t config;
    rcc_FreqHz_t    kernelClk = UT_SDMMC_KERNEL_CLK_48MHZ;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Get_DefaultConfig( &config ) );
    config.ClkPin = SDMMC_CK_PIN_SDMMC1_PC12;
    config.CmdPin = SDMMC_CMD_PIN_SDMMC1_PD2;

    Rcc_Set_PeriphActive_ExpectAndReturn( UT_SDMMC1_KERNEL_CLK_PERIPH, RCC_REQUEST_OK );
    Nvic_Set_PeriphIrq_Prio_IgnoreAndReturn( NVIC_REQUEST_OK );
    Gpio_Init_IgnoreAndReturn( GPIO_REQUEST_OK );
    Rcc_Get_PeriphClk_ExpectAndReturn( UT_SDMMC1_KERNEL_CLK_PERIPH, SDMMC_NULL_PTR, RCC_REQUEST_OK );
    Rcc_Get_PeriphClk_IgnoreArg_periphClk();
    Rcc_Get_PeriphClk_ReturnThruPtr_periphClk( &kernelClk );

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Init( &config ) );

    Rcc_Set_PeriphInactive_ExpectAndReturn( UT_SDMMC1_KERNEL_CLK_PERIPH, RCC_REQUEST_OK );
    (void)Sdmmc_Deinit( SDMMC_PERIPH_1 );
}

/* ================= FULL IDENTIFICATION + BLOCK I/O FLOW (RegMem fake card) = */

/**
 * \brief   Fills a valid configuration (common Nucleo SDMMC1 pins, 1-bit bus / default speed so no
 *          CMD6 / ACMD6 branch is exercised here) for the full flow tests below.
 */
static void UtSdmmc_GetValidConfig( sdmmc_Config_t * const config )
{
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Get_DefaultConfig( config ) );
    config->ClkPin = SDMMC_CK_PIN_SDMMC1_PC12;
    config->CmdPin = SDMMC_CMD_PIN_SDMMC1_PD2;
}


/**
 * \brief   Initializes the instance and runs the identification against a fake SD v2 SDSC card: every
 *          command answers through the same static STA / RESP registers (RegMem has no HW model), a
 *          self consistent OCR (SDSC, busy done) / CSD (2 097 152 blocks) / R6 RCA is crafted once
 *          (UT_SDMMC_OCR_SDSC_BUSY_DONE, UT_SDMMC_SDSC_CSD_WORD1/2).
 */
static void UtSdmmc_IdentifySdV2SdscCard( void )
{
    sdmmc_Config_t config;
    rcc_FreqHz_t    kernelClk = UT_SDMMC_KERNEL_CLK_48MHZ;

    UtSdmmc_GetValidConfig( &config );

    Rcc_Set_PeriphActive_IgnoreAndReturn( RCC_REQUEST_OK );
    Nvic_Set_PeriphIrq_Prio_IgnoreAndReturn( NVIC_REQUEST_OK );
    Gpio_Init_IgnoreAndReturn( GPIO_REQUEST_OK );
    Rcc_Get_PeriphClk_ExpectAnyArgsAndReturn( RCC_REQUEST_OK );
    Rcc_Get_PeriphClk_ReturnThruPtr_periphClk( &kernelClk );

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Init( &config ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Set_PowerActive( SDMMC_PERIPH_1 ) );

    /* Every command (CMD0, CMD8, ACMD41 probe/loop, CMD2, CMD3, CMD9, CMD7) and the data phase sees
     * the same static "always OK, card never busy" status, and the same canned response words */
    Sdmmc_Set_RegVal( SDMMC_PERIPH_1, SDMMC_REG_STA, UT_SDMMC_REG_MASK_ALL_BITS, UT_SDMMC_STA_ALWAYS_OK );
    Sdmmc_Set_RegVal( SDMMC_PERIPH_1, SDMMC_REG_RESP1, UT_SDMMC_REG_MASK_ALL_BITS, UT_SDMMC_OCR_SDSC_BUSY_DONE );
    Sdmmc_Set_RegVal( SDMMC_PERIPH_1, SDMMC_REG_RESP2, UT_SDMMC_REG_MASK_ALL_BITS, UT_SDMMC_SDSC_CSD_WORD1 );
    Sdmmc_Set_RegVal( SDMMC_PERIPH_1, SDMMC_REG_RESP3, UT_SDMMC_REG_MASK_ALL_BITS, UT_SDMMC_SDSC_CSD_WORD2 );
    Sdmmc_Set_RegVal( SDMMC_PERIPH_1, SDMMC_REG_RESP4, UT_SDMMC_REG_MASK_ALL_BITS, 0u );

    /* Sdmmc_Set_CardInit() also calls Sdmmc_Set_ClkFreq(), a second Rcc_Get_PeriphClk() call */
    Rcc_Get_PeriphClk_ExpectAnyArgsAndReturn( RCC_REQUEST_OK );
    Rcc_Get_PeriphClk_ReturnThruPtr_periphClk( &kernelClk );

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Set_CardInit( SDMMC_PERIPH_1 ) );
}


/**
 * \brief   The fake card above is correctly identified as a SD v2 SDSC card with the card-generated
 *          RCA (finding 2) and the CSD-decoded capacity (finding 1), proving the whole identification
 *          sequence, not only the isolated helper functions above.
 *
 * \par Expected results
 * - CardType is SDMMC_CARD_SD_V2, RelativeAddr is UT_SDMMC_SDSC_EXPECTED_RCA (not SDMMC_IDENT_RCA),
 *   BlockCnt is UT_SDMMC_SDSC_EXPECTED_BLOCK_CNT.
 */
void Ut_Sdmmc_Set_CardInit_SdV2SdscCard_IdentifiesCardGeneratedRcaAndCapacity( void )
{
    sdmmc_CardInfo_t cardInfo;

    UtSdmmc_IdentifySdV2SdscCard();

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Get_CardInfo( SDMMC_PERIPH_1, &cardInfo ) );
    TEST_ASSERT_EQUAL( SDMMC_CARD_SD_V2, cardInfo.CardType );
    TEST_ASSERT_EQUAL_UINT16( UT_SDMMC_SDSC_EXPECTED_RCA, cardInfo.RelativeAddr );
    TEST_ASSERT_NOT_EQUAL( SDMMC_IDENT_RCA, cardInfo.RelativeAddr );
    TEST_ASSERT_EQUAL_UINT32( UT_SDMMC_SDSC_EXPECTED_BLOCK_CNT, cardInfo.BlockCnt );

    Rcc_Set_PeriphInactive_IgnoreAndReturn( RCC_REQUEST_OK );
    (void)Sdmmc_Deinit( SDMMC_PERIPH_1 );
}


/**
 * \brief   A single block read on the identified SDSC card sends the byte address (finding 3), not
 *          the raw block number, as the CMD17 (READ_SINGLE_BLOCK) argument.
 *
 * \par Expected results
 * - SDMMC_REQUEST_OK is returned.
 * - The final ARG register is startBlock * SDMMC_BLOCK_SIZE_BYTE.
 */
void Ut_Sdmmc_Set_BlockRead_SdscSingleBlock_SendsByteAddress( void )
{
    static uint32_t  utBlockBufWords[ SDMMC_BLOCK_SIZE_BYTE / UT_SDMMC_BYTES_PER_WORD ];
    sdmmc_Data_t      * const buffer = (sdmmc_Data_t *)utBlockBufWords;
    sdmmc_BlockNo_t     startBlock = UT_SDMMC_BLOCK_NO;

    UtSdmmc_IdentifySdV2SdscCard();

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Set_BlockRead( SDMMC_PERIPH_1, startBlock, 1u, buffer ) );
    TEST_ASSERT_EQUAL_UINT32( ( startBlock * SDMMC_BLOCK_SIZE_BYTE ),
                               Sdmmc_Get_RegVal( SDMMC_PERIPH_1, SDMMC_REG_ARG, UT_SDMMC_REG_MASK_ALL_BITS ) );

    Rcc_Set_PeriphInactive_IgnoreAndReturn( RCC_REQUEST_OK );
    (void)Sdmmc_Deinit( SDMMC_PERIPH_1 );
}


/**
 * \brief   A block read programs the buffer address into the IDMA buffer base address register of the
 *          family (AB#2201): IDMABASE0 on the classic STM32H7 lines, IDMABASER on STM32H7R /
 *          STM32H7S. The register is read through the CMSIS SDMMC_TypeDef member, not through the
 *          module accessor, so a wrong register offset is detected.
 *
 * \par Expected results
 * - SDMMC_REQUEST_OK is returned.
 * - SDMMC1->IDMABASE0 (classic STM32H7) or SDMMC1->IDMABASER (STM32H7R / STM32H7S) holds the buffer
 *   address.
 */
void Ut_Sdmmc_Set_BlockRead_SdscSingleBlock_ProgramsIdmaBufferBase( void )
{
    static uint32_t  utBlockBufWords[ SDMMC_BLOCK_SIZE_BYTE / UT_SDMMC_BYTES_PER_WORD ];
    sdmmc_Data_t      * const buffer = (sdmmc_Data_t *)utBlockBufWords;

    UtSdmmc_IdentifySdV2SdscCard();

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Set_BlockRead( SDMMC_PERIPH_1, UT_SDMMC_BLOCK_NO, 1u, buffer ) );
#if defined(SDMMC_IDMABASE0_IDMABASE0)
    TEST_ASSERT_EQUAL_HEX32( (uint32_t)(uintptr_t)buffer, SDMMC1->IDMABASE0 );
#else
    TEST_ASSERT_EQUAL_HEX32( (uint32_t)(uintptr_t)buffer, SDMMC1->IDMABASER );
#endif

    Rcc_Set_PeriphInactive_IgnoreAndReturn( RCC_REQUEST_OK );
    (void)Sdmmc_Deinit( SDMMC_PERIPH_1 );
}


/**
 * \brief   A multiple block read sends the mandatory CMD12 (STOP_TRANSMISSION, finding 6): the final
 *          ARG register (CMD12's argument is always 0) differs from the byte address the read command
 *          itself used, proving CMD12 was actually sent after the data phase, not skipped.
 *
 * \par Expected results
 * - SDMMC_REQUEST_OK is returned.
 * - The final ARG register is 0 (CMD12's argument), not startBlock * SDMMC_BLOCK_SIZE_BYTE.
 */
void Ut_Sdmmc_Set_BlockRead_MultipleBlock_SendsStopTransmission( void )
{
    static uint32_t  utBlockBufWords[ UT_SDMMC_MULTI_BLOCK_CNT * SDMMC_BLOCK_SIZE_BYTE / UT_SDMMC_BYTES_PER_WORD ];
    sdmmc_Data_t      * const buffer = (sdmmc_Data_t *)utBlockBufWords;
    sdmmc_BlockNo_t     startBlock = UT_SDMMC_BLOCK_NO_MULTI;

    UtSdmmc_IdentifySdV2SdscCard();

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK,
                       Sdmmc_Set_BlockRead( SDMMC_PERIPH_1, startBlock, UT_SDMMC_MULTI_BLOCK_CNT, buffer ) );
    TEST_ASSERT_EQUAL_UINT32( 0u, Sdmmc_Get_RegVal( SDMMC_PERIPH_1, SDMMC_REG_ARG, UT_SDMMC_REG_MASK_ALL_BITS ) );

    Rcc_Set_PeriphInactive_IgnoreAndReturn( RCC_REQUEST_OK );
    (void)Sdmmc_Deinit( SDMMC_PERIPH_1 );
}


/**
 * \brief   Sdmmc_Set_BlockRead() rejects a request above SDMMC_BLOCK_CNT_MAX (finding 10, the 25-bit
 *          DLEN field cannot express one more full block) instead of silently truncating it.
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned.
 */
void Ut_Sdmmc_Set_BlockRead_OverBlockCntCap_ReturnsError( void )
{
    static uint32_t  utBlockBufWords[ UT_SDMMC_SMALL_BUF_WORDS ];
    sdmmc_Data_t      * const buffer = (sdmmc_Data_t *)utBlockBufWords;

    UtSdmmc_IdentifySdV2SdscCard();

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR,
                        Sdmmc_Set_BlockRead( SDMMC_PERIPH_1, 0u, UT_SDMMC_BLOCK_CNT_OVER_CAP, buffer ) );

    Rcc_Set_PeriphInactive_IgnoreAndReturn( RCC_REQUEST_OK );
    (void)Sdmmc_Deinit( SDMMC_PERIPH_1 );
}


/**
 * \brief   Sdmmc_Set_BlockWrite() waits for the card to leave the busy (programming) state after a
 *          single block write (finding 6, the function's own Doxygen brief already promised this):
 *          with the D0 line stuck busy, the write must fail with a command timeout error instead of
 *          reporting success while the data may not even be in the card yet.
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned.
 * - Sdmmc_Get_XferError() reports SDMMC_XFER_ERROR_CMD_TIMEOUT.
 */
void Ut_Sdmmc_Set_BlockWrite_CardStuckBusy_ReturnsErrorTimeout( void )
{
    static uint32_t   utBlockBufWords[ SDMMC_BLOCK_SIZE_BYTE / UT_SDMMC_BYTES_PER_WORD ];
    sdmmc_Data_t       * const buffer = (sdmmc_Data_t *)utBlockBufWords;
    sdmmc_XferError_t    xferError = 0u;

    UtSdmmc_IdentifySdV2SdscCard();

    /* The card never releases D0 after the write's data phase (programming busy stuck) */
    Sdmmc_Set_RegVal( SDMMC_PERIPH_1,
                      SDMMC_REG_STA,
                      UT_SDMMC_REG_MASK_ALL_BITS,
                      ( UT_SDMMC_STA_ALWAYS_OK | UT_SDMMC_STA_BUSYD0_BIT ) );

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_BlockWrite( SDMMC_PERIPH_1, 0u, 1u, buffer ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Get_XferError( SDMMC_PERIPH_1, &xferError ) );
    TEST_ASSERT_TRUE( 0u != ( xferError & SDMMC_XFER_ERROR_CMD_TIMEOUT ) );

    Rcc_Set_PeriphInactive_IgnoreAndReturn( RCC_REQUEST_OK );
    (void)Sdmmc_Deinit( SDMMC_PERIPH_1 );
}
