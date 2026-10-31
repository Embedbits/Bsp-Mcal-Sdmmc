/**
 * \author Mr.Nobody
 * \file Sdmmc_Reg.h
 * \ingroup Sdmmc
 * \brief Sdmmc module Reg component header file
 *
 * This component contains the functionality for register operations. It is
 * private to the module (the register access is not shared with other
 * modules). The SDMMC instances are multi-instance on the later STM32H5
 * lines (SDMMC1 and SDMMC2): every accessor takes the instance
 * identification and addresses the register of that one instance only.
 *
 */

#ifndef SDMMC_REG_SDMMC_REG_H
#define SDMMC_REG_SDMMC_REG_H

#ifdef __cplusplus
extern "C" {
#endif

/* ============================= INCLUDES =================================== */
#include "Sdmmc_Types.h"                    /* Module types definition        */
/* ============================= TYPEDEFS =================================== */

/** \brief List of the SDMMC registers used by the module (one set per instance) */
typedef enum
{
    SDMMC_REG_POWER = 0u, /**< SDMMC power control register           */
    SDMMC_REG_CLKCR,      /**< SDMMC clock control register           */
    SDMMC_REG_ARG,        /**< SDMMC argument register                */
    SDMMC_REG_CMD,        /**< SDMMC command register                 */
    SDMMC_REG_RESPCMD,    /**< SDMMC command response register        */
    SDMMC_REG_RESP1,      /**< SDMMC response 1 register              */
    SDMMC_REG_RESP2,      /**< SDMMC response 2 register              */
    SDMMC_REG_RESP3,      /**< SDMMC response 3 register              */
    SDMMC_REG_RESP4,      /**< SDMMC response 4 register              */
    SDMMC_REG_DTIMER,     /**< SDMMC data timer register              */
    SDMMC_REG_DLEN,       /**< SDMMC data length register             */
    SDMMC_REG_DCTRL,      /**< SDMMC data control register            */
    SDMMC_REG_DCOUNT,     /**< SDMMC data counter register            */
    SDMMC_REG_STA,        /**< SDMMC status register                  */
    SDMMC_REG_ICR,        /**< SDMMC interrupt clear register         */
    SDMMC_REG_MASK,       /**< SDMMC mask register                    */
    SDMMC_REG_IDMACTRL,   /**< SDMMC DMA control register             */
    SDMMC_REG_IDMABSIZE,  /**< SDMMC DMA buffer size register         */
    SDMMC_REG_IDMABASER,  /**< SDMMC DMA buffer base address register */
    SDMMC_REG_IDMALAR,    /**< SDMMC DMA linked list address register */
    SDMMC_REG_IDMABAR,    /**< SDMMC DMA linked list memory base reg. */
    SDMMC_REG_FIFO,       /**< SDMMC data FIFO register               */
    SDMMC_REG_CNT         /**< Count of available registers           */
}   sdmmc_RegId_t;

/* ========================= SYMBOLIC CONSTANTS ============================= */

/* ========================= EXPORTED MACROS ================================ */

/* ========================= EXPORTED VARIABLES ============================= */

/* ======================== EXPORTED FUNCTIONS ============================== */

/* ---------------------------- Generic accessors --------------------------- */

void                    Sdmmc_Set_RegBit            ( sdmmc_PeriphId_t periphId,
                                                      sdmmc_RegId_t regId,
                                                      uint32_t bitMask );
void                    Sdmmc_Reset_RegBit          ( sdmmc_PeriphId_t periphId,
                                                      sdmmc_RegId_t regId,
                                                      uint32_t bitMask );
uint32_t                Sdmmc_Get_RegBit            ( sdmmc_PeriphId_t periphId,
                                                      sdmmc_RegId_t regId,
                                                      uint32_t bitMask );

void                    Sdmmc_Set_RegVal            ( sdmmc_PeriphId_t periphId,
                                                      sdmmc_RegId_t regId,
                                                      uint32_t regMask,
                                                      uint32_t regValue );
uint32_t                Sdmmc_Get_RegVal            ( sdmmc_PeriphId_t periphId,
                                                      sdmmc_RegId_t regId,
                                                      uint32_t regMask );

/* ----------------------------- Register protocol -------------------------- */

sdmmc_RequestState_t    Sdmmc_Reg_Wait_RegBitSet    ( sdmmc_PeriphId_t periphId,
                                                      sdmmc_RegId_t regId,
                                                      uint32_t bitMask );
sdmmc_RequestState_t    Sdmmc_Reg_Wait_RegBitClr    ( sdmmc_PeriphId_t periphId,
                                                      sdmmc_RegId_t regId,
                                                      uint32_t bitMask );

#ifdef __cplusplus
}
#endif

#endif /* SDMMC_REG_SDMMC_REG_H */
