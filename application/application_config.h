/**
 * Copyright (c) 2024 NewmanIsTheStar
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef APPLICATION_CONFIG_H
#define APPLICATION_CONFIG_H

#include <limits.h>

#define APP_CONFIG_FILE_NAME "usurper.cfg"

typedef enum
{
    AUTOMATION_UNDEFINED          =   0,            
    AUTOMATION_ENABLED            =   1,           
    AUTOMATION_DISABLED           =   2,          
    
    NO_AUTOMATION                 =   4294967295     // force enum to be 4 bytes long 
} AUTOMATION_STATE_E;

/*
* Application Configuration memory structure
* Modification Rule 1 -- copy this structure, append a version number(format "_VERSION_X") and place at the bottom of this file before making changes
* Modification Rule 2 -- the first member must be version and the last memeber must be crc             
* Modification Rule 3 -- do not reorder or resize existing members, add new members immediately above crc
* Modification Rule 4 -- add an upgrade function to convert from the previous version and add this function to the config_info table
* Modification Rule 5 -- the struct size must never reduce as conversions occur within memory allocated for the latest version
*/

// current version of application variables
typedef struct
{   
    int version;  
    
    char irrigation_enable;
    char day_schedule_enable[7];
    int day_start[7];
    int day_duration[7];
    int day_start_alternate[7];
    int day_duration_alternate[7];    
    char schedule_opportunity_start[32];
    char schedule_opportunity_duration[32];
    int weather_station_enable;
    char weather_station_ip[32];
    int wind_threshold;
    int rain_week_threshold;
    int rain_day_threshold;
    int relay_normally_open;
    int gpio_number;
    int led_pattern;
    int led_speed;
    int led_number;
    int led_pin;
    int led_rgbw;
    int use_led_strip_to_indicate_irrigation_status;
    int led_pattern_when_irrigation_active;
    int led_pattern_when_irrigation_terminated;
    int led_sustain_duration; 
    int led_strip_remote_enable;  
    char led_strip_remote_ip[6][32];  
    char govee_light_ip[32]; 
    int use_govee_to_indicate_irrigation_status;
    int govee_irrigation_active_red;
    int govee_irrigation_active_green; 
    int govee_irrigation_active_blue;    
    int govee_irrigation_usurped_red;
    int govee_irrigation_usurped_green;
    int govee_irrigation_usurped_blue;
    int govee_sustain_duration;
    int soil_moisture_threshold[16];
    int zone_max;
    int zone_gpio[16];
    char zone_name[16][32];
    char zone_enable[16];    
    int zone_duration[16][7];
    int outside_temperature_threshold;    
    int anemometer_remote_enable;
    char anemometer_remote_ip[32]; 

    // junk   
    int thermostat_enable;
    int heating_gpio;
    int cooling_gpio;
    int fan_gpio;
    int heating_to_cooling_lockout_mins;
    int minimum_heating_on_mins;
    int minimum_cooling_on_mins;
    int minimum_heating_off_mins;
    int minimum_cooling_off_mins;
    int thermostat_mode;   
    int max_cycles_per_hour;
    int setpoint_number;
    char setpoint_name[16][32];     // obsolete
    int setpoint_temperaturex10[32];  
    int thermostat_hysteresis; 
    int setpoint_start_mow[32];  
    int setpoint_mode[32];  
    char powerwall_ip[32];
    char powerwall_hostname[32];  
    char powerwall_password[32];
    int grid_down_heating_setpoint_decrease;
    int grid_down_cooling_setpoint_increase;
    int grid_down_heating_disable_battery_level;
    int grid_down_heating_enable_battery_level;
    int grid_down_cooling_disable_battery_level;
    int grid_down_cooling_enable_battery_level;    
    char temperature_sensor_remote_ip[6][32]; 
    int thermostat_mode_button_gpio;
    int thermostat_increase_button_gpio;
    int thermostat_decrease_button_gpio;
    int thermostat_temperature_sensor_clock_gpio;
    int thermostat_temperature_sensor_data_gpio;
    int thermostat_seven_segment_display_clock_gpio;
    int thermostat_seven_segment_display_data_gpio; 
    int thermostat_display_brightness;
    int thermostat_display_num_digits;
    int setpoint_heating_temperaturex10[32]; 
    int setpoint_cooling_temperaturex10[32];  

    uint16_t crc;
        
} APP_CONFIG_T;


// extern for all that #include this header file
extern APP_CONFIG_T *cfg;


// previous non-volatile data stuctures -- these are used when upgrading


#endif
