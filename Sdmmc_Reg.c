/**
 * \author Mr.Nobody
 * \file Sdmmc_Reg.c
 * \ingroup Sdmmc
 * \brief Sdmmc module Reg component source file
 *
 * This component contains the functionality for register operations of the
 * multi-instance SDMMC peripheral: every accessor takes the instance
 * identification in addition to the register identification, the address is
 * built from the instance base address and the byte offset of the register
 * inside the CMSIS SDMMC_TypeDef structure.
 *
 */

/* ============================= INCLUDES =================================== */
#include "Sdmmc_Reg.h"                      /* Module Reg component header    */
#include "Stm32.h"                          /* Device registers definition    */
#include "stddef.h"                         /* offsetof() definition          */

/* ========================== PRIVATE DECLARATIONS =========================== */

/** \brief Count of read-back iterations of a wait on a register bit */
#define SDMMC_REG_WAIT_TIMEOUT_RAW     ( 10000u )

/** \brief Register value without any bit set */
#define SDMMC_REG_BITS_CLEAR           ( 0u )

/* =========================== LOCAL VARIABLES ============================== */

/** \brief Base address of every available SDMMC instance, indexed by sdmmc_PeriphId_t */
static SDMMC_TypeDef * const sdmmc_InstanceBase[ SDMMC_PERIPH_CNT ] =
{
#if defined(SDMMC1)
    SDMMC1, /**< SDMMC_PERIPH_1 base address */
#endif
#if defined(SDMMC2)
    SDMMC2, /**< SDMMC_PERIPH_2 base address */
#endif
};

_Static_assert( ( sizeof( sdmmc_InstanceBase ) / sizeof( SDMMC_TypeDef * ) ) == SDMMC_PERIPH_CNT,
                 "Sdmmc_Reg: sdmmc_InstanceBase has incorrect size." );


/** \brief Byte offset of every used SDMMC register inside SDMMC_TypeDef, indexed by sdmmc_RegId_t */
static const uint32_t sdmmc_RegOffset[ SDMMC_REG_CNT ] =
{
    offsetof( SDMMC_TypeDef, POWER     ), /**< SDMMC_REG_POWER     */
    offsetof( SDMMC_TypeDef, CLKCR     ), /**< SDMMC_REG_CLKCR     */
    offsetof( SDMMC_TypeDef, ARG       ), /**< SDMMC_REG_ARG       */
    offsetof( SDMMC_TypeDef, CMD       ), /**< SDMMC_REG_CMD       */
    offsetof( SDMMC_TypeDef, RESPCMD   ), /**< SDMMC_REG_RESPCMD   */
    offsetof( SDMMC_TypeDef, RESP1     ), /**< SDMMC_REG_RESP1     */
    offsetof( SDMMC_TypeDef, RESP2     ), /**< SDMMC_REG_RESP2     */
    offsetof( SDMMC_TypeDef, RESP3     ), /**< SDMMC_REG_RESP3     */
    offsetof( SDMMC_TypeDef, RESP4     ), /**< SDMMC_REG_RESP4     */
    offsetof( SDMMC_TypeDef, DTIMER    ), /**< SDMMC_REG_DTIMER    */
    offsetof( SDMMC_TypeDef, DLEN      ), /**< SDMMC_REG_DLEN      */
    offsetof( SDMMC_TypeDef, DCTRL     ), /**< SDMMC_REG_DCTRL     */
    offsetof( SDMMC_TypeDef, DCOUNT    ), /**< SDMMC_REG_DCOUNT    */
    offsetof( SDMMC_TypeDef, STA       ), /**< SDMMC_REG_STA       */
    offsetof( SDMMC_TypeDef, ICR       ), /**< SDMMC_REG_ICR       */
    offsetof( SDMMC_TypeDef, MASK      ), /**< SDMMC_REG_MASK      */
    offsetof( SDMMC_TypeDef, IDMACTRL  ), /**< SDMMC_REG_IDMACTRL  */
    offsetof( SDMMC_TypeDef, IDMABSIZE ), /**< SDMMC_REG_IDMABSIZE */
#if defined(SDMMC_IDMABASE0_IDMABASE0)
    offsetof( SDMMC_TypeDef, IDMABASE0 ), /**< SDMMC_REG_IDMABASE0 */
    offsetof( SDMMC_TypeDef, IDMABASE1 ), /**< SDMMC_REG_IDMABASE1 */
#else
    offsetof( SDMMC_TypeDef, IDMABASER ), /**< SDMMC_REG_IDMABASER */
#endif
    offsetof( SDMMC_TypeDef, FIFO      ), /**< SDMMC_REG_FIFO      */
};

_Static_assert( ( sizeof( sdmmc_RegOffset ) / sizeof( uint32_t ) ) == SDMMC_REG_CNT,
                 "Sdmmc_Reg: sdmmc_RegOffset has incorrect size." );

/* ========================== PRIVATE FUNCTIONS ============================== */

/**
 * \brief Builds the register address of an instance / register pair
 *
 * \param periphId [in] : Instance identification.
 * \param regId    [in] : Register identification.
 *
 * \return Address of the register, or SDMMC_NULL_PTR for an invalid parameter.
 */
static volatile uint32_t * Sdmmc_Reg_GetAddr( sdmmc_PeriphId_t periphId, sdmmc_RegId_t regId )
{
    volatile uint32_t *regAddr = SDMMC_NULL_PTR;

    if( ( SDMMC_PERIPH_CNT > periphId ) &&
        ( SDMMC_REG_CNT    > regId    )    )
    {
        regAddr = (volatile uint32_t *)( (uint8_t *)sdmmc_InstanceBase[periphId] + sdmmc_RegOffset[regId] );
    }
    else
    {
        /* Invalid instance or register ID, no address is built */
        regAddr = SDMMC_NULL_PTR;
    }

    return ( regAddr );
}

/* ========================= EXPORTED FUNCTIONS =============================== */

/**
 * \brief Sets the register bit(s) with the given mask.
 *
 * \param periphId [in] : SDMMC instance ID
 * \param regId    [in] : SDMMC register ID
 * \param bitMask  [in] : Mask to apply to the register
 */
void Sdmmc_Set_RegBit( sdmmc_PeriphId_t periphId, sdmmc_RegId_t regId, uint32_t bitMask )
{
    volatile uint32_t *regAddr = Sdmmc_Reg_GetAddr( periphId, regId );

    if( SDMMC_NULL_PTR != regAddr )
    {
        *regAddr |= bitMask;
    }
    else
    {
        /* Invalid instance or register ID, no action required */
    }
}


/**
 * \brief Resets the register bit(s) with the given mask.
 *
 * \param periphId [in] : SDMMC instance ID
 * \param regId    [in] : SDMMC register ID
 * \param bitMask  [in] : Mask to apply to the register
 */
void Sdmmc_Reset_RegBit( sdmmc_PeriphId_t periphId, sdmmc_RegId_t regId, uint32_t bitMask )
{
    volatile uint32_t *regAddr = Sdmmc_Reg_GetAddr( periphId, regId );

    if( SDMMC_NULL_PTR != regAddr )
    {
        *regAddr &= ~bitMask;
    }
    else
    {
        /* Invalid instance or register ID, no action required */
    }
}


/**
 * \brief Gets the register bit(s) value with the given mask.
 *
 * \param periphId [in] : SDMMC instance ID
 * \param regId    [in] : SDMMC register ID
 * \param bitMask  [in] : Mask to apply to the register
 *
 * \return Register bit value with applied mask, SDMMC_REG_BITS_CLEAR for an invalid parameter.
 */
uint32_t Sdmmc_Get_RegBit( sdmmc_PeriphId_t periphId, sdmmc_RegId_t regId, uint32_t bitMask )
{
    volatile uint32_t *regAddr = Sdmmc_Reg_GetAddr( periphId, regId );
    uint32_t            retValue = SDMMC_REG_BITS_CLEAR;

    if( SDMMC_NULL_PTR != regAddr )
    {
        retValue = ( *regAddr & bitMask );
    }
    else
    {
        /* Invalid instance or register ID, no bit is set */
        retValue = SDMMC_REG_BITS_CLEAR;
    }

    return ( retValue );
}


/**
 * \brief Updates the register value with the given mask and value.
 *
 * \param periphId [in] : SDMMC instance ID
 * \param regId    [in] : SDMMC register ID
 * \param regMask  [in] : Mask to apply to the register
 * \param regValue [in] : Value to set in the register
 */
void Sdmmc_Set_RegVal( sdmmc_PeriphId_t periphId, sdmmc_RegId_t regId, uint32_t regMask, uint32_t regValue )
{
    volatile uint32_t *regAddr = Sdmmc_Reg_GetAddr( periphId, regId );

    if( SDMMC_NULL_PTR != regAddr )
    {
        *regAddr = ( ( *regAddr & ~regMask ) | ( regValue & regMask ) );
    }
    else
    {
        /* Invalid instance or register ID, no action required */
    }
}


/**
 * \brief Gets the register value with the given mask.
 *
 * \param periphId [in] : SDMMC instance ID
 * \param regId    [in] : SDMMC register ID
 * \param regMask  [in] : Mask to apply to the register
 *
 * \return Register value with applied mask, SDMMC_REG_BITS_CLEAR for an invalid parameter.
 */
uint32_t Sdmmc_Get_RegVal( sdmmc_PeriphId_t periphId, sdmmc_RegId_t regId, uint32_t regMask )
{
    volatile uint32_t *regAddr = Sdmmc_Reg_GetAddr( periphId, regId );
    uint32_t            retValue = SDMMC_REG_BITS_CLEAR;

    if( SDMMC_NULL_PTR != regAddr )
    {
        retValue = ( *regAddr & regMask );
    }
    else
    {
        /* Invalid instance or register ID, no bit is set */
        retValue = SDMMC_REG_BITS_CLEAR;
    }

    return ( retValue );
}


/**
 * \brief Waits (bounded) until every bit of the mask is set in the register.
 *
 * \param periphId [in] : SDMMC instance ID
 * \param regId    [in] : SDMMC register ID
 * \param bitMask  [in] : Mask of the bit(s) to wait for
 *
 * \return SDMMC_REQUEST_OK once every bit of the mask is set, SDMMC_REQUEST_ERROR on timeout.
 */
sdmmc_RequestState_t Sdmmc_Reg_Wait_RegBitSet( sdmmc_PeriphId_t periphId, sdmmc_RegId_t regId, uint32_t bitMask )
{
    sdmmc_RequestState_t retState = SDMMC_REQUEST_ERROR;
    uint32_t              bitValue = SDMMC_REG_BITS_CLEAR;

    for( uint32_t idx = 0u;
         ( SDMMC_REG_WAIT_TIMEOUT_RAW > idx ) &&
         ( bitMask                    != bitValue ) ;
         idx++ )
    {
        bitValue = Sdmmc_Get_RegBit( periphId, regId, bitMask );
    }

    if( bitMask == bitValue )
    {
        retState = SDMMC_REQUEST_OK;
    }
    else
    {
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Waits (bounded) until every bit of the mask is cleared in the register.
 *
 * \param periphId [in] : SDMMC instance ID
 * \param regId    [in] : SDMMC register ID
 * \param bitMask  [in] : Mask of the bit(s) to wait for
 *
 * \return SDMMC_REQUEST_OK once every bit of the mask is cleared, SDMMC_REQUEST_ERROR on timeout.
 */
sdmmc_RequestState_t Sdmmc_Reg_Wait_RegBitClr( sdmmc_PeriphId_t periphId, sdmmc_RegId_t regId, uint32_t bitMask )
{
    sdmmc_RequestState_t retState = SDMMC_REQUEST_ERROR;
    uint32_t              bitValue = bitMask;

    for( uint32_t idx = 0u;
         ( SDMMC_REG_WAIT_TIMEOUT_RAW > idx ) &&
         ( SDMMC_REG_BITS_CLEAR       != bitValue ) ;
         idx++ )
    {
        bitValue = Sdmmc_Get_RegBit( periphId, regId, bitMask );
    }

    if( SDMMC_REG_BITS_CLEAR == bitValue )
    {
        retState = SDMMC_REQUEST_OK;
    }
    else
    {
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}

