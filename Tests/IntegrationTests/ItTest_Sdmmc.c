/**
 * \author Mr.Nobody
 * \file ItTest_Sdmmc.c
 * \ingroup Sdmmc
 * \brief Integration tests of the Sdmmc module on target.
 *
 * Sdmmc module runs on the MCU together with the real SDMMC1 / GPIO / RCC / NVIC hardware. A bare
 * Nucleo board carries no SD card socket, so these tests verify what a single board without a card
 * can prove without the card itself: the module initializes and deinitializes without a fault with
 * the common Nucleo SDMMC1 wiring (CK = PC12, CMD = PD2, D0..D3 = PC8..PC11), the GPIO pin
 * configuration does not fault, the clock and bus width setters do not fault, and the card
 * identification correctly reports an error (no card present, CMD0/CMD8/ACMD41 time out) instead of
 * a fault. SDMMC2 and the real SD/eMMC protocol sequence need a card and are not part of this set.
 * SDMMC1 exists on every classic STM32H7 line in scope of this branch and on STM32H7R / STM32H7S
 * (unlike STM32H503 on STM32H5), so this file has no "no peripheral on this line" branch.
 *
 * Used resources:
 * - SDMMC1 (kernel clock PLL1Q on classic STM32H7, PLL2S on STM32H7R / STM32H7S)
 * - Rcc initialized by \ref setUp with the clock configuration of the test set (AB#2205): the
 *   default configuration (system clock HSI 64 MHz, voltage scale of the reset - a board without its
 *   supply configuration cannot change it) and the SDMMC kernel clock 96 MHz from HSI, PLL1 Q on the
 *   classic STM32H7 lines, PLL2 S on STM32H7R / STM32H7S - the test firmware runs from HSI with all
 *   PLLs stopped
 * - GPIO PC8..PC12, PD2 (SDMMC1 default pins) - not wired to a real card, only the
 *   configuration and the identification timeout are checked (no fault)
 */

/* ============================= INCLUDES =================================== */
#include "unity.h"                          /* Unity testing framework        */
#include "IntegrationTesting.h"             /* Integration testing on target  */
#include "Sdmmc_Port.h"                     /* Module under test              */
#include "Rcc_Port.h"                       /* PLL of the kernel clock        */
/* ============================= TYPEDEFS =================================== */

/* ======================= FORWARD DECLARATIONS ============================= */

static void                 ItSdmmc_Init_Clock       ( void );
static sdmmc_RequestState_t ItSdmmc_InitDefaultPins( sdmmc_Config_t * const config );

/* ========================= SYMBOLIC CONSTANTS ============================= */

/** Interrupt priority used by the tests */
#define IT_SDMMC_IRQ_PRIO                    ( 5u )

/** PLL input divider of the kernel clock: HSI 64 MHz / 4 = 16 MHz reference */
#define IT_SDMMC_PLL_M                       ( 4u )

#if defined(STM32H7RS)
/** PLL of the SDMMC kernel clock on STM32H7R / STM32H7S (pll2_s_ck, reset value of SDMMC12SEL) */
#define IT_SDMMC_PLL                         ( RCC_PLL_2 )

/** VCO 16 MHz x 48 = 768 MHz (the wide VCO range starts at 400 MHz on STM32H7R / STM32H7S) */
#define IT_SDMMC_PLL_N                       ( 48u )

/** Output S 768 MHz / 8 = 96 MHz */
#define IT_SDMMC_PLL_S                       ( 8u )
#else
/** PLL of the SDMMC kernel clock on the classic STM32H7 lines (pll1_q_ck, reset value of SDMMCSEL) */
#define IT_SDMMC_PLL                         ( RCC_PLL_1 )

/** VCO 16 MHz x 24 = 384 MHz */
#define IT_SDMMC_PLL_N                       ( 24u )

/** Output Q 384 MHz / 4 = 96 MHz */
#define IT_SDMMC_PLL_Q                       ( 4u )
#endif /* STM32H7RS */

/* ========================== LOCAL VARIABLES =============================== */

/* ============================= TEST SETUP ================================= */

void setUp( void )
{
    ItSdmmc_Init_Clock();
}


void tearDown( void )
{
    /* Peripheral state is cleared by system reset after the test case */
}

/* ========================== LOCAL FUNCTIONS ================================ */

/**
 * \brief Initializes Rcc with the clock configuration of the test set (AB#2205): the default
 *        configuration and the SDMMC kernel clock 96 MHz (PLL1 Q on the classic STM32H7 lines, PLL2 S
 *        on STM32H7R / STM32H7S). The default clock configuration of the test firmware runs from HSI
 *        with all PLLs stopped, and without the kernel clock no SDMMC command ever ends.
 */
static void ItSdmmc_Init_Clock( void )
{
    rcc_ConfigStruct_t clockConfig;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_DefaultConfig( &clockConfig ) );

    clockConfig.Pll_Config[ IT_SDMMC_PLL ].Pll_Source   = RCC_PLL_SRC_HSI;
    clockConfig.Pll_Config[ IT_SDMMC_PLL ].M_Divider    = IT_SDMMC_PLL_M;
    clockConfig.Pll_Config[ IT_SDMMC_PLL ].N_Multiplier = IT_SDMMC_PLL_N;
    clockConfig.Pll_Config[ IT_SDMMC_PLL ].P_Divider    = 0u;
    clockConfig.Pll_Config[ IT_SDMMC_PLL ].R_Divider    = 0u;
#if defined(STM32H7RS)
    clockConfig.Pll_Config[ IT_SDMMC_PLL ].Q_Divider    = 0u;
    clockConfig.Pll_Config[ IT_SDMMC_PLL ].S_Divider    = IT_SDMMC_PLL_S;
    clockConfig.Pll_Config[ IT_SDMMC_PLL ].T_Divider    = 0u;
#else
    clockConfig.Pll_Config[ IT_SDMMC_PLL ].Q_Divider    = IT_SDMMC_PLL_Q;
#endif /* STM32H7RS */

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Init( &clockConfig ) );
}


/**
 * \brief Fills a default configuration with the common Nucleo SDMMC1 1-bit pin set.
 *
 * \param config [out]: Pointer to the configuration structure filled in place.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
static sdmmc_RequestState_t ItSdmmc_InitDefaultPins( sdmmc_Config_t * const config )
{
    sdmmc_RequestState_t retState = Sdmmc_Get_DefaultConfig( config );

    if( SDMMC_REQUEST_OK == retState )
    {
        config->PeriphId    = SDMMC_PERIPH_1;
        config->IrqPriority = IT_SDMMC_IRQ_PRIO;
        config->ClkPin      = SDMMC_CK_PIN_SDMMC1_PC12;
        config->CmdPin      = SDMMC_CMD_PIN_SDMMC1_PD2;
        config->DataPin[0]  = SDMMC_DATA_PIN_SDMMC1_D0_PC8;
    }
    else
    {
        /* Default configuration itself failed, nothing else to fill */
    }

    return ( retState );
}

/* =============================== TESTS ==================================== */

/**
 * \brief The module version is reported without a fault.
 * \par Expected results
 * \ref Sdmmc_Get_ModuleVersion returns major version 1.
 */
void It_Sdmmc_Get_ModuleVersion_ReturnsVersion( void )
{
    sdmmc_ModuleVersion_t version = Sdmmc_Get_ModuleVersion();

    TEST_ASSERT_EQUAL_UINT8( 1u, version.Major );
}


/**
 * \brief The module initializes with the common Nucleo SDMMC1 wiring and deinitializes, without
 *        a fault (no card inserted, so the card stays SDMMC_CARD_ABSENT / SDMMC_CARD_PRESENT).
 * \par Expected results
 * \ref Sdmmc_Init returns \ref SDMMC_REQUEST_OK, \ref Sdmmc_Deinit returns \ref SDMMC_REQUEST_OK.
 */
void It_Sdmmc_Init_DefaultPins_ReturnsOk( void )
{
    sdmmc_Config_t config;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, ItSdmmc_InitDefaultPins( &config ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Init( &config ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Deinit( SDMMC_PERIPH_1 ) );
}


/**
 * \brief The card identification on an instance with no card inserted reports an error (command
 *        timeout) instead of a fault.
 * \par Expected results
 * \ref Sdmmc_Set_CardInit returns \ref SDMMC_REQUEST_ERROR, the card state is
 * \ref SDMMC_CARD_ERROR.
 */
void It_Sdmmc_Set_CardInit_NoCardInserted_ReturnsErrorNoFault( void )
{
    sdmmc_Config_t    config;
    sdmmc_CardState_t cardState = SDMMC_CARD_READY;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, ItSdmmc_InitDefaultPins( &config ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Init( &config ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Set_PowerActive( SDMMC_PERIPH_1 ) );

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_CardInit( SDMMC_PERIPH_1 ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Get_CardState( SDMMC_PERIPH_1, &cardState ) );
    TEST_ASSERT_EQUAL( SDMMC_CARD_ERROR, cardState );

    (void)Sdmmc_Deinit( SDMMC_PERIPH_1 );
}


/**
 * \brief Setting the sampling tuning is always rejected: classic STM32H7 has no DLYB peripheral at
 *        all (see the README), not merely "Dlyb module not implemented yet" as on STM32H5.
 * \par Expected results
 * \ref Sdmmc_Set_Tuning always returns \ref SDMMC_REQUEST_ERROR.
 */
void It_Sdmmc_Set_Tuning_Call_ReturnsErrorNoDlyb( void )
{
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_Tuning( SDMMC_PERIPH_1 ) );
}


/**
 * \brief The bus width setter does not fault on an initialized instance (no card wired, width is
 *        still accepted by the host registers).
 * \par Expected results
 * \ref Sdmmc_Set_BusWidth returns \ref SDMMC_REQUEST_OK for the 1-bit bus (MaxBusWidth default).
 */
void It_Sdmmc_Set_BusWidth_DefaultPins_ReturnsOkNoFault( void )
{
    sdmmc_Config_t config;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, ItSdmmc_InitDefaultPins( &config ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Init( &config ) );

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Set_BusWidth( SDMMC_PERIPH_1, SDMMC_BUS_WIDTH_1 ) );

    (void)Sdmmc_Deinit( SDMMC_PERIPH_1 );
}
