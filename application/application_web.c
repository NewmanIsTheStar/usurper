/**
 * Copyright (c) 2024 NewmanIsTheStar
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */


#include "pico/cyw43_arch.h"
#include "calendar.h"
#include "pluto.h"
#include "system_web.h"
#include "application_web.h"

// global variables
APP_WEB_VARIABLES_T app_web;

/*!
 * \brief Initialize web interface variables
 *
 * \return 0 on success
 */
int application_web_init(void)
{
    // zero web structure
    memset(&app_web, 0, sizeof(app_web));
    
    app_web.outside_temperature = 0;
    app_web.wind_speed = 0;
    app_web.daily_rain = 0;
    app_web.weekly_rain = 0;
    app_web.trailing_seven_days_rain = 0;
    app_web.us_last_rx_packet = 0;  
    app_web.soil_moisture[0] = 0; 

    app_web.irrigation_override_enable = 0; 

    STRNCPY(app_web.last_usurped_timestring,"never", sizeof(app_web.last_usurped_timestring));
    STRNCPY(app_web.last_completed_timestring,"never", sizeof(app_web.last_completed_timestring));    
    STRNCPY(app_web.watchdog_timestring,"never", sizeof(app_web.watchdog_timestring));

    app_web.led_current_pattern = 0;
    app_web.led_current_transition_delay = 0;
    app_web.led_last_request_ip[0] = 0;   

    // set default web page
    set_calendar_html_page();

    return(0);
}