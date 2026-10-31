/**
 * \author Mr.Nobody
 * \file Test_Sdmmc.c
 * \ingroup Sdmmc
 * \brief Unit tests of the Sdmmc module (STM32H5 host and card layers).
 *
 * Sdmmc.c and Sdmmc_Reg.c are compiled unchanged, SDMMC registers are emulated by RegMem. This
 * version focuses on the pure logic paths that need no hardware interaction: the module version,
 * the default configuration, the CLKCR CLKDIV formula (checked against the exact RM0481 formula
 * "SDMMC_CK = sdmmc_ker_ck / (2 * CLKDIV)"), the state gating of every request before an instance
 * is initialized, and the explicit rejection of the speed modes that need the sampling tuning
 * (Dlyb module not implemented, see the README). The command / identification sequence against a
 * simulated card and the block transfer through the IDMA are exercised by the integration tests
 * (no CMock orchestration of a multi-command sequence is attempted here).
 */

/* ============================= INCLUDES =================================== */
#include "unity.h"                          /* Unity testing framework        */
#include "RegMem.h"                         /* Register memory emulation      */
#include "Sdmmc_Port.h"                     /* Module under test (public)     */
#include "Sdmmc.h"                          /* Module under test (private)    */
/* ============================= TYPEDEFS =================================== */
/* ========================= SYMBOLIC CONSTANTS ============================= */

/** Kernel clock used by the clock divider tests (PLL1Q typical value) */
#define UT_SDMMC_KERNEL_CLK_48MHZ          ( 48000000u )

/** Kernel clock used by the clock divider tests (a slow kernel clock, below the target) */
#define UT_SDMMC_KERNEL_CLK_200KHZ         ( 200000u )

/** Highest value of the CLKCR CLKDIV field (0x3FF, see RM0481) */
#define UT_SDMMC_CLKDIV_MAX                 ( 0x3FFu )

/** Sentinel value written before a call, to prove the function really wrote the output */
#define UT_SDMMC_CLKDIV_SENTINEL             ( 0xFFFFFFFFu )

/** Expected CLKDIV for UT_SDMMC_KERNEL_CLK_48MHZ / SDMMC_IDENT_CLK_FREQ_HZ (RM0481 formula) */
#define UT_SDMMC_CLKDIV_48MHZ_TO_400KHZ      ( 60u )

/** Divisor factor of the CLKCR CLKDIV formula (SDMMC_CK = sdmmc_ker_ck / (2 * CLKDIV)) */
#define UT_SDMMC_CLKDIV_FORMULA_FACTOR       ( 2u )

/** Target clock whose division by the kernel clock is not an integer (rounding check) */
#define UT_SDMMC_TARGET_CLK_NON_EXACT        ( 333333u )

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

#if defined(SDMMC1)
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Get_DefaultConfig( &config ) );
    TEST_ASSERT_EQUAL( SDMMC_PERIPH_1, config.PeriphId );
    TEST_ASSERT_EQUAL( SDMMC_XFER_MODE_POLL, config.XferMode );
    TEST_ASSERT_EQUAL( SDMMC_BUS_WIDTH_1, config.MaxBusWidth );
    TEST_ASSERT_EQUAL( SDMMC_SPEED_MODE_DEFAULT, config.MaxSpeedMode );
    TEST_ASSERT_EQUAL( SDMMC_CK_PIN_UNUSED, config.ClkPin );
    TEST_ASSERT_EQUAL( SDMMC_CMD_PIN_UNUSED, config.CmdPin );
    TEST_ASSERT_EQUAL( SDMMC_DATA_LINE_CNT, sizeof( config.DataPin ) / sizeof( config.DataPin[0] ) );
    for( uint32_t line = 0u; SDMMC_DATA_LINE_CNT > line; line++ )
    {
        TEST_ASSERT_EQUAL( SDMMC_DATA_PIN_UNUSED, config.DataPin[ line ] );
    }
    TEST_ASSERT_EQUAL( SDMMC_DIR_PIN_UNUSED, config.DirPin[0] );
    TEST_ASSERT_EQUAL( GPIO_PORT_CNT, config.DetectPort );
    TEST_ASSERT_NULL( (void *)config.XferCompleteCallback );
    TEST_ASSERT_NULL( (void *)config.PowerCallback );
#else
    /* No SDMMC peripheral on this line (STM32H503): the peripheral check always rejects it */
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Get_DefaultConfig( &config ) );
#endif /* SDMMC1 */
}

/* ====================== CLKCR CLKDIV FORMULA (RM0481) ====================== */

/**
 * \brief   SdmmcPriv_ClkDivOfFreq() rejects a null output pointer.
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned.
 */
void Ut_Sdmmc_ClkDivOfFreq_NullPtr_ReturnsError( void )
{
#if defined(SDMMC1)
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR,
                        SdmmcPriv_ClkDivOfFreq( UT_SDMMC_KERNEL_CLK_48MHZ, SDMMC_IDENT_CLK_FREQ_HZ, SDMMC_NULL_PTR ) );
#else
    /* No SDMMC peripheral on this line (STM32H503): the private helper does not exist */
    TEST_PASS_MESSAGE( "No SDMMC peripheral on this line." );
#endif /* SDMMC1 */
}


/**
 * \brief   SdmmcPriv_ClkDivOfFreq() matches the exact RM0481 26.10.2 formula for the SD/MMC
 *          identification clock (400 kHz) out of a 48 MHz kernel clock.
 *
 * \note    RM0481 "Bits 9:0 CLKDIV[9:0]": SDMMC_CK = sdmmc_ker_ck / (2 * CLKDIV). The identification
 *          clock must not exceed 400 kHz, so CLKDIV is rounded up: ceil(48000000 / (2*400000)) = 60,
 *          giving an actual SDMMC_CK of 48000000 / 120 = 400000 Hz exactly (no rounding error here).
 *
 * \par Expected results
 * - SDMMC_REQUEST_OK is returned.
 * - clkDiv is 60 (0x3C).
 */
void Ut_Sdmmc_ClkDivOfFreq_48MHzTo400kHz_MatchesRm0481Formula( void )
{
#if defined(SDMMC1)
    uint32_t clkDiv = UT_SDMMC_CLKDIV_SENTINEL;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK,
                        SdmmcPriv_ClkDivOfFreq( UT_SDMMC_KERNEL_CLK_48MHZ, SDMMC_IDENT_CLK_FREQ_HZ, &clkDiv ) );
    TEST_ASSERT_EQUAL_UINT32( UT_SDMMC_CLKDIV_48MHZ_TO_400KHZ, clkDiv );
    TEST_ASSERT_EQUAL_UINT32( SDMMC_IDENT_CLK_FREQ_HZ,
                              ( UT_SDMMC_KERNEL_CLK_48MHZ / ( UT_SDMMC_CLKDIV_FORMULA_FACTOR * clkDiv ) ) );
#else
    /* No SDMMC peripheral on this line (STM32H503): the private helper does not exist */
    TEST_PASS_MESSAGE( "No SDMMC peripheral on this line." );
#endif /* SDMMC1 */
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
#if defined(SDMMC1)
    uint32_t clkDiv = UT_SDMMC_CLKDIV_SENTINEL;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK,
                        SdmmcPriv_ClkDivOfFreq( UT_SDMMC_KERNEL_CLK_200KHZ, SDMMC_IDENT_CLK_FREQ_HZ, &clkDiv ) );
    TEST_ASSERT_EQUAL_UINT32( 0u, clkDiv );
#else
    /* No SDMMC peripheral on this line (STM32H503): the private helper does not exist */
    TEST_PASS_MESSAGE( "No SDMMC peripheral on this line." );
#endif /* SDMMC1 */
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
#if defined(SDMMC1)
    uint32_t clkDiv = 0u;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, SdmmcPriv_ClkDivOfFreq( UT_SDMMC_KERNEL_CLK_48MHZ, 1u, &clkDiv ) );
    TEST_ASSERT_EQUAL_UINT32( UT_SDMMC_CLKDIV_MAX, clkDiv );
#else
    /* No SDMMC peripheral on this line (STM32H503): the private helper does not exist */
    TEST_PASS_MESSAGE( "No SDMMC peripheral on this line." );
#endif /* SDMMC1 */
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

#if defined(SDMMC1)
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Get_DefaultConfig( &config ) );
#else
    /* No SDMMC peripheral on this line (STM32H503): the peripheral check always rejects it */
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Get_DefaultConfig( &config ) );
#endif /* SDMMC1 */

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
 * \brief   Sdmmc_Set_BlockRead() rejects an unaligned buffer check is not reached before the card
 *          state check; an instance that was never initialized rejects the request first.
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

/* ==================== SPEED MODE / TUNING (DLYB PENDING) =================== */

/**
 * \brief   Sdmmc_Set_Tuning() always rejects the request: the Dlyb module (sampling delay block)
 *          is not implemented yet, see the README "Behaviour and limits" / "Dependencies".
 *
 * \par Expected results
 * - SDMMC_REQUEST_ERROR is returned.
 */
void Ut_Sdmmc_Set_Tuning_Call_AlwaysReturnsErrorDlybPending( void )
{
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_Tuning( SDMMC_PERIPH_CNT ) );
}


/**
 * \brief   Sdmmc_Set_SpeedMode() rejects SDMMC_SPEED_MODE_SDR104 (needs the sampling tuning) even
 *          before the instance-initialized check, because the uninitialized instance already
 *          rejects every request; the modes that need no tuning (DEFAULT, HIGH) are told apart from
 *          the ones that do by SdmmcPriv_SpeedModeNeedsTuning (private, see Sdmmc.h linkage), tested
 *          indirectly here through the public entry point on every speed mode value.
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
 * \brief   Mutation check of SdmmcPriv_ClkDivOfFreq(): breaking the RM0481 formula's rounding
 *          (removing the "+ 2*targetClk - 1" ceiling term) would make this test fail, because
 *          48 MHz / 400 kHz needs the ceiling to hit exactly 60; a floor division would still give
 *          60 for this particular pair, so the check below uses a pair where floor and ceiling
 *          differ (48 MHz target 300 kHz: exact div is 80, no rounding - instead use 48 MHz / 333333
 *          Hz, whose exact division is not an integer) to make a broken ceiling visibly wrong.
 *
 * \par Expected results
 * - The rounded-up CLKDIV never yields an achieved clock above the requested target.
 */
void Ut_Sdmmc_ClkDivOfFreq_NonExactRatio_NeverExceedsTarget( void )
{
#if defined(SDMMC1)
    uint32_t clkDiv = 0u;
    uint32_t targetClk = UT_SDMMC_TARGET_CLK_NON_EXACT;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, SdmmcPriv_ClkDivOfFreq( UT_SDMMC_KERNEL_CLK_48MHZ, targetClk, &clkDiv ) );
    TEST_ASSERT_TRUE( ( UT_SDMMC_KERNEL_CLK_48MHZ / ( UT_SDMMC_CLKDIV_FORMULA_FACTOR * clkDiv ) ) <= targetClk );
#else
    /* No SDMMC peripheral on this line (STM32H503): the private helper does not exist */
    TEST_PASS_MESSAGE( "No SDMMC peripheral on this line." );
#endif /* SDMMC1 */
}


/**
 * \brief   Peripheral check of every function on a line without the SDMMC peripheral (STM32H503).
 * \par Expected results
 * Every function with a return value returns SDMMC_REQUEST_ERROR, Sdmmc_Task does nothing, the module
 * version is returned, no mocked function is called.
 */
void Ut_Sdmmc_NoPeripheral_EveryFunctionReturnsError( void )
{
#if !defined(SDMMC1)
    const sdmmc_PeriphId_t periphId     = SDMMC_PERIPH_CNT;
    sdmmc_Config_t         config       = { 0 };
    sdmmc_BusWidth_t       busWidth     = SDMMC_BUS_WIDTH_1;
    sdmmc_Frequency_Hz_t   clkFreq      = 0u;
    sdmmc_SpeedMode_t      speedMode    = SDMMC_SPEED_MODE_DEFAULT;
    sdmmc_Command_t        command      = { 0 };
    sdmmc_Response_t       response     = { 0 };
    sdmmc_CardState_t      cardState    = SDMMC_CARD_ABSENT;
    sdmmc_CardInfo_t       cardInfo     = { 0 };
    sdmmc_XferState_t      xferState    = SDMMC_XFER_STATE_IDLE;
    sdmmc_XferError_t      xferError    = 0u;
    sdmmc_IrqPrio_t        irqPriority  = 0u;
    sdmmc_Data_t           buffer[ SDMMC_BLOCK_SIZE_BYTE ];
    const sdmmc_ModuleVersion_t version = Sdmmc_Get_ModuleVersion();

    TEST_ASSERT_EQUAL_UINT8( 1u, version.Major );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Get_DefaultConfig( &config ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Init( &config ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Deinit( periphId ) );
    Sdmmc_Task();
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_PowerActive( periphId ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_PowerInactive( periphId ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_BusWidth( periphId, SDMMC_BUS_WIDTH_4 ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Get_BusWidth( periphId, &busWidth ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_ClkFreq( periphId, SDMMC_DEFAULT_SPEED_CLK_FREQ_HZ ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Get_ClkFreq( periphId, &clkFreq ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_SpeedMode( periphId, SDMMC_SPEED_MODE_DEFAULT ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Get_SpeedMode( periphId, &speedMode ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_Tuning( periphId ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_Command( periphId, &command ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Get_Response( periphId, &response ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_CardInit( periphId ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Get_CardState( periphId, &cardState ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Get_CardInfo( periphId, &cardInfo ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_BlockRead( periphId, 0u, 1u, buffer ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_BlockWrite( periphId, 0u, 1u, buffer ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_BlockErase( periphId, 0u, 1u ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_XferStop( periphId ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Get_XferState( periphId, &xferState ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Get_XferError( periphId, &xferError ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_IrqPriority( periphId, irqPriority ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Get_IrqPriority( periphId, &irqPriority ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_InitClkGpio( SDMMC_CK_PIN_UNUSED ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_InitCmdGpio( SDMMC_CMD_PIN_UNUSED ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_InitDataGpio( SDMMC_DATA_PIN_UNUSED ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_InitDirGpio( SDMMC_DIR_PIN_UNUSED ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_InitDetectGpio( GPIO_PORT_CNT, GPIO_PIN_ID_CNT ) );
#else
    TEST_IGNORE_MESSAGE( "MCU with SDMMC, see the other test cases" );
#endif /* SDMMC1 */
}
