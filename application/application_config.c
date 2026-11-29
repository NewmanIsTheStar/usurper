/**
 * Copyright (c) 2024 NewmanIsTheStar
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "pluto.h"
#include "config.h"
#include "application_config.h"

//#define DISABLE_CONFIG_UPGRADE

APP_CONFIG_T *cfg = NULL;

// application configuration conversion functions
void appcfg_blank_to_v1(void *previous_config);

// table of conversion functions -- these are run sequentially to convert to the latest version
// example: known versions are 1,2,3,4,5 and at start up the software finds version 2 then it will run conversions v2_to_v3, v3_to_v4 and v4_to_v5
CONFIG_CONVERSION_T appcfg_info[] =
{
    {1,      sizeof(APP_CONFIG_T),  offsetof(APP_CONFIG_T, version),   offsetof(APP_CONFIG_T, crc),   &appcfg_blank_to_v1},                 
};

int appcfg_info_rows = NUM_ROWS(appcfg_info);



/*!
 * \brief Set default values for configuration v1
 * 
 * \return 0 on success, -1 on error
 */
void appcfg_blank_to_v1(void *previous_config)
{
    int i;

    if (cfg)
    {
        printf("Initializing applicaton configuration version 1 @ %p\n", cfg);
        
        memset((char *)cfg, 0, sizeof(APP_CONFIG_T));

        // version
        cfg->version = 1;
        
        //home controller
        cfg->hello_world_config_variable[0] = 0;
        sprintf(cfg->hello_world_config_variable, "Hello World");
               
    }
    else
    {
        printf("Failed to initialize applicaiton configruation -- NULL pointer\n");
    }
}



