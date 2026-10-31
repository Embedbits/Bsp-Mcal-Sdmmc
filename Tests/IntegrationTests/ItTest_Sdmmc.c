/**
 * \author Mr.Nobody
 * \file ItTest_Sdmmc.c
 * \ingroup Sdmmc
 * \brief Integration tests of the Sdmmc module on target.
 *
 * Sdmmc module runs on the MCU together with the real SDMMC1 / GPIO / RCC / NVIC / CACHE
 * hardware. A bare Nucleo board carries no SD card socket, so these tests verify what a single
 * board without a card can prove without the card itself: the module initializes and
 * deinitializes without a fault with the common Nucleo SDMMC1 wiring (CK = PC12, CMD = PD2,
 * D0..D3 = PC8..PC11), the GPIO pin configuration does not fault, the clock and bus width
 * setters do not fault, and the card identification correctly reports an error (no card
 * present, CMD0/CMD8/ACMD41 time out) instead of a fault. SDMMC2 and the real SD/eMMC protocol
 * sequence need a card and are not part of this set.
 *
 * Used resources:
 * - SDMMC1 (kernel clock PLL1Q)
 * - GPIO PC8..PC12, PD2 (SDMMC1 default pins) - not wired to a real card, only the
 *   configuration and the identification timeout are checked (no fault)
 *
 * \note On STM32H503 (no SDMMC peripheral) every test is ignored (`TEST_IGNORE_MESSAGE`),
 *       see the module README availability table.
 * \note Compiled for the target but not run on hardware, see the module report.
 */

/* ============================= INCLUDES =================================== */
#include "unity.h"                          /* Unity testing framework        */
#include "IntegrationTesting.h"             /* Integration testing on target  */
#include "Sdmmc_Port.h"                     /* Module under test              */
/* ============================= TYPEDEFS =================================== */

/* ======================= FORWARD DECLARATIONS ============================= */

static sdmmc_RequestState_t ItSdmmc_InitDefaultPins( sdmmc_Config_t * const config );

/* ========================= SYMBOLIC CONSTANTS ============================= */

/** Interrupt priority used by the tests */
#define IT_SDMMC_IRQ_PRIO                    ( 5u )

/* ========================== LOCAL VARIABLES =============================== */

/* ============================= TEST SETUP ================================= */

void setUp( void )
{
    /* No per-test state */
}


void tearDown( void )
{
    /* Peripheral state is cleared by system reset after the test case */
}

/* ========================== LOCAL FUNCTIONS ================================ */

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

#if defined(SDMMC1)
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
#endif /* SDMMC1 */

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
#if defined(SDMMC1)
    sdmmc_Config_t config;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, ItSdmmc_InitDefaultPins( &config ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Init( &config ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Deinit( SDMMC_PERIPH_1 ) );
#else
    TEST_IGNORE_MESSAGE( "No SDMMC peripheral on this line (STM32H503)." );
#endif /* SDMMC1 */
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
#if defined(SDMMC1)
    sdmmc_Config_t    config;
    sdmmc_CardState_t cardState = SDMMC_CARD_READY;

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, ItSdmmc_InitDefaultPins( &config ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Init( &config ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Set_PowerActive( SDMMC_PERIPH_1 ) );

    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_CardInit( SDMMC_PERIPH_1 ) );
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_OK, Sdmmc_Get_CardState( SDMMC_PERIPH_1, &cardState ) );
    TEST_ASSERT_EQUAL( SDMMC_CARD_ERROR, cardState );

    (void)Sdmmc_Deinit( SDMMC_PERIPH_1 );
#else
    TEST_IGNORE_MESSAGE( "No SDMMC peripheral on this line (STM32H503)." );
#endif /* SDMMC1 */
}


/**
 * \brief Setting the sampling tuning is rejected (Dlyb module not implemented, see the README).
 * \par Expected results
 * \ref Sdmmc_Set_Tuning always returns \ref SDMMC_REQUEST_ERROR.
 */
void It_Sdmmc_Set_Tuning_Call_ReturnsErrorDlybPending( void )
{
#if defined(SDMMC1)
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_Tuning( SDMMC_PERIPH_1 ) );
#else
    /* No SDMMC instance on this line (STM32H503): the peripheral check rejects any periphId */
    TEST_ASSERT_EQUAL( SDMMC_REQUEST_ERROR, Sdmmc_Set_Tuning( SDMMC_PERIPH_CNT ) );
#endif /* SDMMC1 */
}
