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
#include "system_config.h"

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
    int i, j;

    if (cfg)
    {
        printf("Initializing applicaton configuration version 1 @ %p\n", cfg);
        
        memset((char *)cfg, 0, sizeof(APP_CONFIG_T));

        // version
        cfg->version = 1;

        sys->personality = SPRINKLER_CONTROLLER;

        cfg->irrigation_enable = 1; 
        memset(cfg->day_schedule_enable, 0, sizeof(cfg->day_schedule_enable));          
        memset(cfg->day_start, 0, sizeof(cfg->day_start));          
        memset(cfg->day_duration, 0, sizeof(cfg->day_duration));          
        memset(cfg->day_start_alternate, 0, sizeof(cfg->day_start_alternate));          
        memset(cfg->day_duration_alternate, 0, sizeof(cfg->day_duration_alternate));          
        memset(cfg->schedule_opportunity_start, 0, sizeof(cfg->schedule_opportunity_start));          
        memset(cfg->schedule_opportunity_duration, 0, sizeof(cfg->schedule_opportunity_duration));          
        cfg->weather_station_enable = 0; 
        memset(cfg->weather_station_ip, 0, sizeof(cfg->weather_station_ip));  
        cfg->wind_threshold = 15; 
        cfg->rain_week_threshold = 50; 
        cfg->rain_day_threshold = 10; 
        cfg->relay_normally_open = false; 
        cfg->gpio_number = -1;        
        cfg->led_pattern = 0; 
        cfg->led_speed = 100; 
        cfg->led_number = 0; 
        cfg->led_pin = -1; 
        cfg->led_rgbw = 0; 
        cfg->use_led_strip_to_indicate_irrigation_status = 0; 
        cfg->led_pattern_when_irrigation_active = 0; 
        cfg->led_pattern_when_irrigation_terminated = 0; 
        cfg->led_sustain_duration = 0; 
        cfg->led_strip_remote_enable = 0; 
        memset(cfg->led_strip_remote_ip, 0, sizeof(cfg->led_strip_remote_ip));          
        memset(cfg->govee_light_ip, 0, sizeof(cfg->govee_light_ip));     
        cfg->use_govee_to_indicate_irrigation_status = 0; 
        cfg->govee_irrigation_active_red = 0; 
        cfg->govee_irrigation_active_green = 0; 
        cfg->govee_irrigation_active_blue = 0; 
        cfg->govee_irrigation_usurped_red = 0; 
        cfg->govee_irrigation_usurped_green = 0; 
        cfg->govee_irrigation_usurped_blue = 0; 
        cfg->govee_sustain_duration = 0; 
        memset(cfg->soil_moisture_threshold, 0, sizeof(cfg->soil_moisture_threshold)); 
        cfg->zone_max = 1; 
        memset(cfg->zone_gpio, -1, sizeof(cfg->zone_gpio)); 
        memset(cfg->zone_name, 0, sizeof(cfg->zone_name)); 
        memset(cfg->zone_enable, 0, sizeof(cfg->zone_enable)); 
        for(i = 0; i < 16; i++)
        {
            sprintf(cfg->zone_name[i], "Zone %d", j);
            cfg->zone_enable[i] = 1;

            for (j=0; j < 7; j++)
            {                      
                cfg->zone_duration[i][j] = 0;
            }
        }        
        cfg->outside_temperature_threshold = 50; 
        cfg->anemometer_remote_enable = 0; 
        memset(cfg->anemometer_remote_ip, 0, sizeof(cfg->anemometer_remote_ip));   

    }
    else
    {
        printf("Failed to initialize applicaiton configruation -- NULL pointer\n");
    }
}



