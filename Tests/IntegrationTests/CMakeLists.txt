#===================== Integration tests configuration ========================#
# Integration tests of Sdmmc module on target (Nucleo board). Registered in module
# CMakeLists.txt by IntegrationTesting_AddPath() and created by
# IntegrationTesting_Generate() in "IntegrationTest" build
# (see EmBi_Platform/CMake/IntegrationTesting/README.md).
#
# The test set is independent - target interface (entry point, initialization,
# fault handlers, system reset) is implemented by ItTarget_Sdmmc.c and
# all libraries of the firmware are listed here. No Cache_Lib: this checkout has
# no Cache module for STM32H7 yet, see the module README "Dependencies".

# StartUp calls BspMain() - the entry point of the test firmware is provided by
# the test set (BspMain.h, ItTarget_Sdmmc.c)
if(NOT TARGET BspMain_Lib)
    add_library(BspMain_Lib INTERFACE)
    target_include_directories(BspMain_Lib INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
endif()

IntegrationTesting_Add_Test(
    NAME            Sdmmc
    TEST_SOURCE     ItTest_Sdmmc.c
    SOURCES         ItTarget_Sdmmc.c    # Target interface of the test set
    LINK_LIBS       StartUp_Lib         # Startup code (calls BspMain)
                    Nvic_Lib            # Fault handlers, system reset (ItTarget)
                    Sdmmc_Lib
                    Gpio_Lib            # Pin configuration
                    Rcc_Lib             # Kernel clock
    TIMEOUT         60
)
