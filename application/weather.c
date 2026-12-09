/**
 * Copyright (c) 2024 NewmanIsTheStar
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include <stdio.h>
#include <stdlib.h>

#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"
#include "pico/util/datetime.h"
//#include "hardware/rtc.h"
#include "hardware/watchdog.h"
#include <hardware/flash.h>

#include "lwip/netif.h"
#include "lwip/ip4_addr.h"
#include "lwip/apps/lwiperf.h"
#include "lwip/opt.h"
#include "lwip/sockets.h"
#include "lwip/sys.h"

#include "FreeRTOS.h"
#include "FreeRTOSConfig.h"
#include "task.h"

#include "stdarg.h"

#include "watchdog.h"
#include "weather.h"
// #include "flash.h"
#include "calendar.h"
#include "utility.h"
#include "config.h"
#include "led_strip.h"
#include "message.h"
#include "pluto.h"
#include "application_web.h"
#include "mqtt.h"
#include "application_config.h"
#include "system_config.h"
#include "system_web.h"

#define BUF_SIZE (900)
#define RELAY_GPIO_PIN (3)
#define MAX_WINDSPEED (50)
#define OVERRIDE_DURATION_MAX (60*60*24*7)

typedef enum
{
    WEATHER_READ_SUCCESS = 0,
    WEATHER_READ_FAILED = 1,
} WEATHER_QUERY_STATUS_T;

typedef enum
{
    IRRIGATION_OFF = 0,
    IRRIGATION_IN_PROGRESS = 1,
    IRRIGATION_TERMINATED = 2,
    IRRIGATION_DISRUPTED = 3,
} IRRIGATION_STATE_T;

typedef enum
{
    LIGHT_DEFAULT = 0,
    LIGHT_IN_PROGRESS = 1,
    LIGHT_TERMINATED = 2,
    LIGHT_SUSTAIN = 3,
} LIGHT_STATE_T;

// prototypes
WEATHER_QUERY_STATUS_T query_weather_station(void);
int receive_weather_info_from_ecowitt(unsigned char *rx_bytes, int rx_len);
void hex_dump_to_string(const uint8_t *bptr, uint32_t len, char *out_string, int out_len);
int accumulate_trailing_seven_day_total_rain(int daily_rain, int weekday);
bool terminate_irrigation_due_to_weather (void);
IRRIGATION_STATE_T control_irrigation_relays(void);
int control_moodlight(IRRIGATION_STATE_T irrigation_state, bool reset);
int control_led_strip(IRRIGATION_STATE_T irrigation_state, bool reset);
int schedule_change_affecting_active_irrigation(int start_mow, int end_mow, bool reset);
int syslog_report_weather (void);
int set_led_strips(int pattern, int speed);
void irrigation_relay_override(void);

// external variables
// extern NON_VOL_VARIABLES_T config;
extern APP_WEB_VARIABLES_T app_web;

// global variables
int irrigation_finished_mow = 0;
int led_strip_sustain_until_mow = 0;
bool led_strip_sustain_in_progress = false;
int govee_sustain_until_mow = 0;
bool govee_sustain_in_progress = false;
static int test_zone = -1;
static int test_duration_sec = -1;


//ecowitt request messages                 HDR   HDR   CMD                  LEN   CHECKSUM
const unsigned char request_live_data[] = {0xff, 0xff, CMD_GW1000_LIVEDATA, 0x03, 0x2a};
const unsigned char request_rain_data[] = {0xff, 0xff, CMD_READ_RAIN,       0x03, 0x5a};


typedef struct ECOWITT_REQUEST_STRUCT
{
    const unsigned char *request;
    const size_t request_len;
} ECOWITT_REQUEST_T;

const ECOWITT_REQUEST_T aEcowittRequests[] =
{
    {request_live_data, sizeof(request_live_data)},
    {request_rain_data, sizeof(request_rain_data)}    
};


typedef struct ECOWITTT_PARAMETER_STUCT
{
    unsigned char id;
    char *name;
    char *units;
    unsigned char num_bytes;
    unsigned char *latest_value;
} ECOWITT_PARAMETER_T;

// raw bytes of relevant parameters extracted from received packets
static unsigned char raw_outsidetemp[2]     = {0,0};
static unsigned char raw_windspeed[2]       = {0,0};
static unsigned char raw_dailyrain[4]       = {0,0,0,0};
static unsigned char raw_weeklyrain[4]      = {0,0,0,0};
static unsigned char raw_monthlyrain[4]     = {0,0,0,0};
static unsigned char raw_soilmoisture1[16]  = {0};

const ECOWITT_PARAMETER_T aEcowittParameters[] =
{
    //item tag                 name                            units              num_bytes    store
    {ITEM_INTEMP,              "Inside Temperature",           "C x 10",          2,           NULL},
    {ITEM_INHUMI,              "Inside Humidity",              "%%",               1,           NULL},
    {ITEM_ABSBARO,             "Absolute Pressure",            "hpa",             2,           NULL},
    {ITEM_RELBARO,             "Relative Pressure",            "hpa",             2,           NULL},
    {ITEM_OUTTEMP,             "Outside Temperature",           "C x 10",         2,           raw_outsidetemp},
    {ITEM_OUTHUMI,             "Outside Humidity",              "%%",              1,           NULL},        
    {ITEM_WINDDIRECTION,       "Wind Direction",                "360°",           2,           NULL},
    {ITEM_WINDSPEED,           "Wind Speed",                    "m/s",            2,           raw_windspeed},    
    {ITEM_GUSTSPEED,           "Gust Speed",                    "m/s",            2,           NULL},  
    {ITEM_LIGHT,               "Light",                         "m/s",            4,           NULL},  
    {ITEM_UV,                  "UV",                            "m/s",            2,           NULL},  
    {ITEM_UVI,                 "UV Index",                      "m/s",            1,           NULL},  
    {ITEM_DAYLWINDMAX,         "Wind Day Max",                  "m/s",            2,           NULL},  
    {ITEM_Piezo_Rain_Rate,     "Rain Rate",                     "mm/h",           2,           NULL},  
    {ITEM_Piezo_Event_Rain,    "Rain Event",                    "units",          2,           NULL},  
    {ITEM_Piezo_Hourly_Rain,   "Rain Hourly",                   "mm",             2,           NULL},  
    {ITEM_Piezo_Daily_Rain,    "Rain Daily",                    "mm",             4,           raw_dailyrain},  
    {ITEM_Piezo_Weekly_Rain,   "Rain Weekly",                   "mm",             4,           raw_weeklyrain},  
    {ITEM_Piezo_Monthly_Rain,  "Rain Monthly",                  "mm",             4,           raw_monthlyrain},  
    {ITEM_Piezo_yearly_Rain,   "Rain Yearly",                   "mm",             4,           NULL},  
    {ITEM_Piezo_Gain10,        "Piezo Gain",                    "gainx10",        20,          NULL},  
    {ITEM_RST_RainTime,        "Rain Time",                     "units",          3,           NULL},   
    {0x7a,                     "Rain Unknown1",                 "units",          1,           NULL},
    {0x7b,                     "Rain Unknown2",                 "units",          1,           NULL},  
    {0x6c,                     "Unknown",                       "units",          4,           NULL},  // len 4 is guess  
    {ITEM_SOILMOISTURE1,       "Soil Moisture 1",               "%%",             1,           raw_soilmoisture1},      
};



/*!
 * \brief Monitor weather and control relay based on conditions and schedule
 *
 * \param params unused garbage
 * 
 * \return nothing
 */
void weather_task(void *params)
{
    IRRIGATION_STATE_T irrigation_state = IRRIGATION_OFF;
    WEATHER_QUERY_STATUS_T weather_query_status = WEATHER_READ_SUCCESS;   
    int iNumFailedQueries = 0;    
    int delay_seconds = 0;
    int zone = 0;
    int i, j;

    printf("weather_task started\n");
    sys->personality = SPRINKLER_CONTROLLER;    // TODO: reenable USURPER personality

    // fixed configuration of zone names -- at present user cannot alter zone names or disable zones
    for(i = 0; i < 16; i++)
    {
        sprintf(cfg->zone_name[i], "Zone %d", j);
        cfg->zone_enable[i] = 1;
    }    

    if ((sys->personality == SPRINKLER_USURPER) || (sys->personality == SPRINKLER_CONTROLLER))
    {        
        // initialize irigation relay gpio pins
        sanitize_irrigation_relay_gpio_set();
        for (zone = 0; zone < cfg->zone_max; zone++)
        {
            if (gpio_valid(cfg->zone_gpio[zone]))
            {
                if (!initialize_relay_gpio(cfg->zone_gpio[zone]))
                {
                    gpio_put(cfg->zone_gpio[zone], cfg->relay_normally_open?0:1);
                }  
            }
        }
    }

    while (true)
    {
        if ((sys->personality == SPRINKLER_USURPER) || (sys->personality == SPRINKLER_CONTROLLER))
        { 
            if (cfg->weather_station_enable)
            {
                // get weather info
                weather_query_status = query_weather_station();

                switch(weather_query_status)
                {            
                case WEATHER_READ_SUCCESS:
                    syslog_report_weather();                   
                    iNumFailedQueries = 0;
                    break;

                default:
                case WEATHER_READ_FAILED:
                    iNumFailedQueries++;

                    if (iNumFailedQueries > 3)
                    {
                        invalidate_weather_variables();
                    }

                    if (iNumFailedQueries > 30)
                    {
                        send_syslog_message("usurper", "Failed to read from weather station 30 times. ---REBOOT---.");    

                        // reboot
                        pluto_application_restart(REBOOT_WEATHER_FAILURE);
                    }          
                    break;
                }
            }

            if (!app_web.irrigation_override_enable)
            {
                // normal irrigation
                irrigation_state = control_irrigation_relays();

                if (irrigation_state != IRRIGATION_DISRUPTED)
                {
                    if (cfg->use_govee_to_indicate_irrigation_status)
                    {
                        control_moodlight(irrigation_state, false);
                    }

                    if (cfg->use_led_strip_to_indicate_irrigation_status)
                    {
                        control_led_strip(irrigation_state, false);
                    }
                }
            }
            else
            {
                // either web ui or mqtt temporarily overriding scheduled operation
                irrigation_relay_override();
            }

            // sleep until start of next minute or someone sends us a notification (web ui or mqtt)
            delay_seconds = (60 - get_real_time_clock_seconds());
            CLIP(delay_seconds, 1, 60);
            ulTaskNotifyTakeIndexed(0, pdTRUE, pdMS_TO_TICKS(delay_seconds*1000));
        }  
        else
        {
            SLEEP_MS(60000); 
        }   

        // tell watchdog task that we are still alive
        watchdog_pulse((int *)params);               
    }
}


/*!
 * \brief Request weather information and store response
 * \param[out] app_web.outside_temperature  global variable used by user interface                         
 * \param[out] app_web.wind_speed           global variable used by user interface                    
 * \param[out] app_web.daily_rain           global variable used by user interface                   
 * \param[out] app_web.weekly_rain          global variable used by user interface 
 * \param[out] app_web.soil_moisture[0]     global variable used by user interface  
 * \return WEATHER_READ_SUCCESS or WEATHER_READ_FAILED
 */
WEATHER_QUERY_STATUS_T query_weather_station(void)
{
    int err = WEATHER_READ_SUCCESS;
    int ret;
    int wrote_bytes;
    int read_bytes;
    static int msg_to_snd;
    int retry;
    fd_set readset;
    struct timeval tv;  
    unsigned char rx_buffer[BUF_SIZE];  
    static int ecowitt_socket = -1;

    // (re)establish socket connection
    if (ecowitt_socket < 0) ecowitt_socket = establish_socket(cfg->weather_station_ip, 45000, SOCK_STREAM);

    if(ecowitt_socket >= 0)
    {
        // send a request selected from one row of the aEcowittRequests table
        wrote_bytes = send(ecowitt_socket, aEcowittRequests[msg_to_snd%NUM_ROWS(aEcowittRequests)].request,
                           aEcowittRequests[msg_to_snd%NUM_ROWS(aEcowittRequests)].request_len, 0);
        msg_to_snd++;

        if (wrote_bytes > 0)
        {
            //printf("read live_data\n");                    
            for (retry=0; retry<5; retry++)
            {
                FD_ZERO(&readset);
                FD_SET(ecowitt_socket, &readset);
                tv.tv_sec = 2;
                tv.tv_usec = 500;

                ret = select(ecowitt_socket + 1, &readset, NULL, NULL, &tv);

                if ((ret > 0) && FD_ISSET(ecowitt_socket, &readset))
                {
                    read_bytes = recv(ecowitt_socket, rx_buffer, BUF_SIZE, 0);

                    if (read_bytes > 0)
                    {
                        //hex_dump(rx_buffer, read_bytes);
                        if (!receive_weather_info_from_ecowitt(rx_buffer, read_bytes))
                        {
                            err = WEATHER_READ_SUCCESS;

                            // store parameters of interest
                            app_web.outside_temperature = (s16_t)ntohs(*((s16_t *)raw_outsidetemp));
                            app_web.wind_speed          = ntohs(*(u16_t *)raw_windspeed);                            
                            app_web.daily_rain          = ntohl(*(u32_t *)raw_dailyrain);                            
                            app_web.weekly_rain         = ntohl(*(u32_t *)raw_weeklyrain);
                            app_web.soil_moisture[0]    = raw_soilmoisture1[0];
                            
                            // clip parameters to sane ranges
                            CLIP(app_web.outside_temperature, -1000, 600);
                            CLIP(app_web.wind_speed, 0, 1100);
                            CLIP(app_web.daily_rain, 0, 2000);
                            CLIP(app_web.soil_moisture[0], 0, 7*2000);                                                                                                                                        
                            break;
                        }
                    }
                    else
                    {
                        err = WEATHER_READ_FAILED;
                    }
                }
                else
                {
                    err = WEATHER_READ_FAILED;
                }  

            }         
        }
        else
        {
            // close socket
            close(ecowitt_socket);
            ecowitt_socket = -1;
            err = WEATHER_READ_FAILED;
        }
    }
    else
    {
        err = WEATHER_READ_FAILED;
    }

    return(err);
}


/*!
 * \brief Extract parameter values from ecowitt response message and store in global table
 *
 * \param[out]  rx_bytes    pointer to array containing message
 * \param[in]   len         length of message  
 * 
 * \return 0 on success, non-zero on error
 */
int receive_weather_info_from_ecowitt(unsigned char *rx_bytes, int rx_len)
{
    int ecowitt_msg_len = 0;
    int computed_checksum = 0;
    int i;
    int j;
    int found_id;
    int complete_msg_received = 0;
    int error = 0;
    bool rx_header = false;


    // check if we have recieved an entire well formed message (simplistic approach -- assume one msg per buffer)
    if (rx_len > 4)
    {
        if ((rx_bytes[0] == 0xff) && (rx_bytes[1] == 0xff))
        {
           //printf("Receieved header 0xff 0xff\n"); 
           rx_header = true;
        }

        ecowitt_msg_len = rx_bytes[3]*256 + rx_bytes[4];
        //printf("Receieved ecowitt message length %d  [bytes %x %x]\n", ecowitt_msg_len, rx_bytes[3], rx_bytes[4]);

        if (rx_header && (rx_len >= ecowitt_msg_len+2))
        {
            //printf("Read bytes conatin complete Ecowitt message.  ecowitt_len = %d  read_bytes = %d\n", ecowitt_msg_len, rx_len); 
            complete_msg_received = 1;

            //compute checksum and compare
            for (i=0; i<(ecowitt_msg_len-1); i++)
            {
                computed_checksum +=rx_bytes[i+2]; 
            }
            if (computed_checksum%256 != rx_bytes[ecowitt_msg_len+1])
            {
                printf("Ecowitt checksum error.  computed = %d  received = %d\n", computed_checksum%256, rx_bytes[ecowitt_msg_len-1]);
                error = 2;
            }
        }
        else
        {
            printf("Ecowitt message ***does not*** fit within current buffer of read bytes.  ecowitt_len = %d  buffer_len = %d\n", ecowitt_msg_len, rx_len);
            error = 3; 
        }
    }

    if (!error && complete_msg_received)
    {
        //record when packet received
        app_web.us_last_rx_packet = time_us_32();
        
        // parse response parameters
        i = 5;  //offset to first parameter following 0xff 0xff CMD LEN1 LEN2

        while (!error && (i < (ecowitt_msg_len-1)))  // parse all bytes except the last which is the checksum
        {            
            found_id = 0;

            // search for parameter id
            for (j=0; j < sizeof(aEcowittParameters)/sizeof(aEcowittParameters[0]); j++)
            {
                if (rx_bytes[i] == aEcowittParameters[j].id)
                {
                    found_id = 1;

                    //printf("Parameter: %s \n", aEcowittParameters[j].name);


                    // check sufficient bytes remain in buffer to extract valid parameter value
                    if ((ecowitt_msg_len - i) >= aEcowittParameters[j].num_bytes)
                    {
                        // index first byte of parameter value
                        i += 1;

                        // check if parameter is one we wish to store
                        if (aEcowittParameters[j].latest_value)
                        {
                            switch (aEcowittParameters[j].num_bytes)
                            {
                                case 1:
                                    aEcowittParameters[j].latest_value[0] = rx_bytes[i];
                                    break;
                                case 2:
                                    aEcowittParameters[j].latest_value[0] = rx_bytes[i];
                                    aEcowittParameters[j].latest_value[1] = rx_bytes[i+1];
                                    break;
                                case 4:
                                    aEcowittParameters[j].latest_value[0] = rx_bytes[i];
                                    aEcowittParameters[j].latest_value[1] = rx_bytes[i+1]; 
                                    aEcowittParameters[j].latest_value[2] = rx_bytes[i+2];
                                    aEcowittParameters[j].latest_value[3] = rx_bytes[i+3];
                                    break;
                                default:
                                    printf("Ecowitt parameter has unhandled number of bytes.  Ignoring.");
                                    break;
                            }
                        }

                        // move index to next parameter
                        i += aEcowittParameters[j].num_bytes; 
                    }
                    else
                    {
                        printf("Ecowitt message parsing stopped @ byte %d due to insufficient bytes remaining.  Parameter ID = 0x%x Parameter length = %d Bytes remaning = %d\n", i, rx_bytes[i], aEcowittParameters[j].num_bytes, ecowitt_msg_len - 1 - i);
                        hex_dump(rx_bytes, rx_len);
                        error = 5;
                        break;
                    }                      
                }       
            }

            if (!found_id)
            {
                printf("Ecowitt message parsing stopped @ byte %d.  Parameter ID not recognized: 0x%x\n", i, rx_bytes[i]);
                error = 4;
                break;
            }  
        }
    }

    return (error);
}


int accumulate_trailing_seven_day_total_rain(int daily_rain, int weekday)
{
    static int day = 0;
    static int daily_rain_accumulator[7] = {0,0,0,0,0,0,0};
    static int current_weekday = 0;
    int seven_day_rain_total = 0;
    int i;
    
    // check if day has changed
    if (weekday != current_weekday)
    {
        // remember current day
        current_weekday = weekday;

        // move to next accumulator bucket and zero it
        day = (day + 1)%7;
        daily_rain_accumulator[day] = 0;
    }
    
    // record credible rain readings 0 - 2m
    if ((daily_rain > 0) && (daily_rain < 2000))
    {
        daily_rain_accumulator[day] = daily_rain;
    }
    
    // sum the accumulator buckets
    for(i=0; i < 7; i++)
    {
        seven_day_rain_total += daily_rain_accumulator[i];
    }

    // if we have been running less than 7 days the calendar week total is more useful
    if (seven_day_rain_total < app_web.weekly_rain)
    {
        seven_day_rain_total = app_web.weekly_rain;
    }

    return(seven_day_rain_total);
}


// /*!
//  * \brief Initialize web interface variables
//  *
//  * \return 0 on success
//  */
// int init_web_variables(void)
// {
//     // zero web structure
//     memset(&web, 0, sizeof(web));

//     app_web.access_point_mode = 0;
    
//     app_web.outside_temperature = 0;
//     app_web.wind_speed = 0;
//     app_web.daily_rain = 0;
//     app_web.weekly_rain = 0;
//     app_web.trailing_seven_days_rain = 0;
//     app_web.us_last_rx_packet = 0;  
//     app_web.soil_moisture[0] = 0; 

//     app_web.irrigation_test_enable = 0; 

//     STRNCPY(app_web.last_usurped_timestring,"never", sizeof(app_web.last_usurped_timestring));
//     STRNCPY(app_web.last_completed_timestring,"never", sizeof(app_web.last_completed_timestring));    
//     STRNCPY(app_web.watchdog_timestring,"never", sizeof(app_web.watchdog_timestring));

//     app_web.status_message[0] = 0;
//     app_web.stack_message[0] = 0;

//     app_web.socket_max = 0;
//     app_web.bind_failures = 0;
//     app_web.connect_failures = 0;  
//     app_web.syslog_transmit_failures = 0;
//     app_web.govee_transmit_failures = 0;
//     app_web.weather_station_transmit_failures = 0;
//     app_web.bind_failures = 0;
//     app_web.connect_failures = 0;   

//     app_web.led_current_pattern = 0;
//     app_web.led_current_transition_delay = 0;
//     app_web.led_last_request_ip[0] = 0;

//     STRNCPY(app_web.software_server,"psycho.badnet", sizeof(app_web.software_server));
//     STRNCPY(app_web.software_url,"fileserver.psycho", sizeof(app_web.software_url));
//     STRNCPY(app_web.software_file,"/pluto.bin", sizeof(app_web.software_file));        

//     // set default web page
//     set_calendar_html_page();

//     return(0);
// }

/*!
 * \brief Invalidate weather web interface variables
 *
 * \return 0 on success
 */
int invalidate_weather_variables(void)
{
    app_web.outside_temperature = 0;
    app_web.wind_speed = 0;
    app_web.daily_rain = 0;
    app_web.weekly_rain = 0;
    //app_web.trailing_seven_days_rain = 0;  // useful for a few days if comms lost to weather station
    app_web.soil_moisture[0] = 0;

    return(0);
}

/*!
 * \brief Open or close relay based on schedule and weather conditions
 * 
 * \return 0 irrigation off, 1 irrigation on, 1 irrigation usurped
 */
IRRIGATION_STATE_T control_irrigation_relays(void)
{
    static IRRIGATION_STATE_T irrigation_state = IRRIGATION_OFF;
    SCHEDULE_QUERY_STATUS_LT irrigation_schedule_status = SCHEDULE_FUTURE; 
    static int active_zone = 0;       
    int weekday;
    int min_now;
    int mow_now;
    int schedule_start_mow = 0;
    int schedule_end_mow = 0;
    int mins_till_irrigation = 0;
    int zone = -1;
    int i = 0;

    // get time in local time zone
    get_dow_and_mod_local_tz(&weekday, &min_now);
    get_mow_local_tz(&mow_now);

    // track last seven days of rain
    app_web.trailing_seven_days_rain = accumulate_trailing_seven_day_total_rain(app_web.daily_rain, weekday);

    // check irrigation schedule
    irrigation_schedule_status = get_next_irrigation_period(&schedule_start_mow, &schedule_end_mow, &mins_till_irrigation, &zone);

    switch(irrigation_schedule_status)
    {
    case SCHEDULE_FUTURE:
        printf("Current Minute of Week = %d.  Next Irrigation begins at Minute of Week = %d.   [%d minutes from now]\n", mow_now, schedule_start_mow, mins_till_irrigation);
        snprintf(app_web.status_message, sizeof(app_web.status_message), "Next irrigation %s at %02d:%02d", day_name(schedule_start_mow/(24*60)), (schedule_start_mow%(24*60))/60, (schedule_start_mow%(24*60))%60);        
        break;   
    case SCHEDULE_NOW:
        if (irrigation_state != IRRIGATION_TERMINATED)
        {
            snprintf(app_web.status_message, sizeof(app_web.status_message), "Irrigation in progress (Zone %d)", zone+1); 
        }
        else
        {
            snprintf(app_web.status_message, sizeof(app_web.status_message), "Irrigation terminated due to weather (Zone %d)", zone+1);    
        }
        break;
    case SCHEDULE_NEVER: // no irrigation scheduled
        snprintf(app_web.status_message, sizeof(app_web.status_message), "No irrigation scheduled"); 
        break;
    default:
        break;
    }        

    // update irrigation state
    switch(irrigation_state)
    {
    case IRRIGATION_DISRUPTED:
        irrigation_state = IRRIGATION_OFF;
        [[fallthrough]]; 
    default:    
    case IRRIGATION_OFF:
        if (irrigation_schedule_status == SCHEDULE_NOW)
        {
            send_syslog_message("usurper", "Irrigation commenced according to schedule");            
            snprintf(app_web.status_message, sizeof(app_web.status_message), "Irrigation in progress (Zone %d)", zone+1);            
            schedule_change_affecting_active_irrigation(schedule_start_mow, schedule_end_mow, true);  // initiate schedule monitoring
            irrigation_state = IRRIGATION_IN_PROGRESS;

            if (terminate_irrigation_due_to_weather())
            {
                irrigation_state = IRRIGATION_TERMINATED;                
            }            
        } 
        break;
    case IRRIGATION_IN_PROGRESS:
        switch(irrigation_schedule_status)
        {
        case SCHEDULE_FUTURE:
            send_syslog_message("usurper", "Irrigation ended according to schedule");
            get_timestamp(app_web.last_completed_timestring, sizeof(app_web.last_completed_timestring), false, true); 
            snprintf(app_web.status_message, sizeof(app_web.status_message), "Next irrigation %s at %02d:%02d", day_name(schedule_start_mow/(24*60)), (schedule_start_mow%(24*60))/60, (schedule_start_mow%(24*60))%60);                                                
            irrigation_state = IRRIGATION_OFF;
            break;
        case SCHEDULE_NOW:
            if (zone != active_zone)
            {
                active_zone = zone;
                schedule_change_affecting_active_irrigation(schedule_start_mow, schedule_end_mow, true);
            } else if (schedule_change_affecting_active_irrigation(schedule_start_mow, schedule_end_mow, false))
            {
                send_syslog_message("usurper", "Irrigation disrupted by schedule alteration\n");
                irrigation_state = IRRIGATION_DISRUPTED;
                control_moodlight(LIGHT_DEFAULT, true);
                control_led_strip(LIGHT_DEFAULT, true);            
            }
            break;
        default:
        case SCHEDULE_NEVER: // no irrigation scheduled
            snprintf(app_web.status_message, sizeof(app_web.status_message), "No irrigation scheduled");    
            break;
        } 
        if (terminate_irrigation_due_to_weather())
        {
            irrigation_state = IRRIGATION_TERMINATED;
        }
        break;
    case IRRIGATION_TERMINATED:
        if (irrigation_schedule_status == SCHEDULE_FUTURE)
        {
            send_syslog_message("usurper", "Previously terminated irrigation period has now reached its scheduled end");
            snprintf(app_web.status_message, sizeof(app_web.status_message), "Next irrigation %s at %02d:%02d", day_name(schedule_start_mow/(24*60)), (schedule_start_mow%(24*60))/60, (schedule_start_mow%(24*60))%60);                                                
            irrigation_state = IRRIGATION_OFF;
        }
        break;        
    }

    // set the gpio output connected to the relay
    if (cfg->irrigation_enable)
    {
        switch (irrigation_state)
        {
        default:
        case IRRIGATION_OFF:
        case IRRIGATION_TERMINATED:
        case IRRIGATION_DISRUPTED:
            // turn off all relays
            for (i=0; i<16; i++)
            {
                if (gpio_valid(cfg->zone_gpio[i]))
                {
                    gpio_put(cfg->zone_gpio[i], cfg->relay_normally_open?0:1);
                    app_web.rmtsw_relay_desired_state[i] = false;
                }
            }
            //printf("IRRIGATION OFF\n"); 
            break;
        case IRRIGATION_IN_PROGRESS:
            // turn off all relays except desired zone        
            for (i=0; i<16; i++)
            {
                if ((i != zone) && gpio_valid(cfg->zone_gpio[i]))
                {
                    gpio_put(cfg->zone_gpio[i], cfg->relay_normally_open?0:1);
                    app_web.rmtsw_relay_desired_state[i] = false;
                }
            }

            SLEEP_MS(1000);

            // turn on relay for desired zone
            if ((zone >= 0) && (zone < cfg->zone_max) && gpio_valid(cfg->zone_gpio[zone]))
            {
                gpio_put(cfg->zone_gpio[zone], cfg->relay_normally_open?1:0);
                app_web.rmtsw_relay_desired_state[i] = true; 
            } 
            //printf("IRRIGATION ON, Zone = %d\n", zone+1);
            break;
        }
        
        mqttsu_relay_refresh();
    }

    return(irrigation_state);
}


/*!
 * \brief Set moodlight colour based on irrigation state
 * 
 * \param[in] irrigation_state  0 irrigation off, 1 irrigation in progress, 2 irrigation usurped
 * \return 0 on success, non-zero on failure
 */
int control_moodlight(IRRIGATION_STATE_T irrigation_state, bool reset)
{
    int err = 0;
    int mow;    
    static int moodlight_state = LIGHT_DEFAULT; 
    static int sustain_start = -1;    
    static int sustain_end = -1;


    if (reset)
    {
        moodlight_state = LIGHT_DEFAULT;
        send_govee_command(1, 0, 0, 0); 
        sustain_start = -1;     
        sustain_end = -1;        
    }

    // update moodlight state based on irrigation state
    switch(moodlight_state)
    {
    case LIGHT_DEFAULT:
        switch(irrigation_state)
        {
            default:
            case IRRIGATION_OFF:
                break;
            case IRRIGATION_IN_PROGRESS:
                moodlight_state = LIGHT_IN_PROGRESS;
                break;
            case IRRIGATION_TERMINATED:
                moodlight_state = LIGHT_TERMINATED;
                break;
        }
        break;
    case LIGHT_IN_PROGRESS:
        switch(irrigation_state)
        {
            case IRRIGATION_OFF:
                moodlight_state = LIGHT_SUSTAIN;
                break;
            default:
            case IRRIGATION_IN_PROGRESS:
                break;
            case IRRIGATION_TERMINATED:
                moodlight_state =LIGHT_TERMINATED;
                break;
        }
        break;
    case LIGHT_TERMINATED:
        switch(irrigation_state)
        {
            case IRRIGATION_OFF:
                moodlight_state = LIGHT_SUSTAIN;
                break; 
            case IRRIGATION_IN_PROGRESS:
                moodlight_state = LIGHT_IN_PROGRESS;
                break;
            default:
            case IRRIGATION_TERMINATED:
                break;                   
        }
        break;
    case LIGHT_SUSTAIN:
        switch(irrigation_state)
        {
            default:
            case IRRIGATION_OFF:
                break;
            case IRRIGATION_IN_PROGRESS:
                moodlight_state = LIGHT_IN_PROGRESS;
                break;
            case IRRIGATION_TERMINATED:
                moodlight_state = LIGHT_TERMINATED;
                break;                                
        }
        break;
    default:
        moodlight_state = LIGHT_DEFAULT;
        break;

    }

    // set moodlight colour based on current state
    switch(moodlight_state)
    {
        default:
        case LIGHT_DEFAULT:
            break;
        case LIGHT_IN_PROGRESS:
            send_govee_command(1, cfg->govee_irrigation_active_red, cfg->govee_irrigation_active_green, cfg->govee_irrigation_active_blue); 
            break;
        case LIGHT_TERMINATED:
            send_govee_command(1, cfg->govee_irrigation_usurped_red, cfg->govee_irrigation_usurped_green, cfg->govee_irrigation_usurped_blue); 
            break;
        case LIGHT_SUSTAIN:
            // check if we are starting a sustain period
            if (sustain_start == -1)
            {
                if(!get_mow_local_tz(&sustain_start))
                {
                    // set the end of the sustain period
                    sustain_end = sustain_start + cfg->govee_sustain_duration;
                }           
            }
            
            // check if we are ending a sustain period
            if(!get_mow_local_tz(&mow))
            {
                if (!mow_between(mow, sustain_start, sustain_end))
                {
                    moodlight_state = LIGHT_DEFAULT;
                    send_govee_command(0,0,0,0); 
                    sustain_start = -1;     
                    sustain_end = -1;                                     
                }
            }                   
            break;
    }

    return(err);
}


/*!
 * \brief Set LED strip pattern based on irrigation state
 * 
 * \param[in] irrigation_state  0 irrigation off, 1 irrigation in progress, 2 irrigation usurped
 * \return 0 on success, non-zero on failure
 */
int control_led_strip(IRRIGATION_STATE_T irrigation_state, bool reset)
{
    int err = 0;
    int mow;    
    static int led_strip_state = LIGHT_DEFAULT; 
    static int sustain_start = -1;    
    static int sustain_end = -1;


    if (reset)
    {
        led_strip_state = LIGHT_DEFAULT;
        set_led_strips(cfg->led_pattern, cfg->led_speed);  
        sustain_start = -1;     
        sustain_end = -1;        
    }

    // update moodlight state based on irrigation state
    switch(led_strip_state)
    {
    case LIGHT_DEFAULT:
        switch(irrigation_state)
        {
            default:
            case IRRIGATION_OFF:
                break;
            case IRRIGATION_IN_PROGRESS:
                led_strip_state = LIGHT_IN_PROGRESS;
                break;
            case IRRIGATION_TERMINATED:
                led_strip_state = LIGHT_TERMINATED;
                break;
        }
        break;
    case LIGHT_IN_PROGRESS:
        switch(irrigation_state)
        {
            case IRRIGATION_OFF:
                led_strip_state = LIGHT_SUSTAIN;
                break;
            default:
            case IRRIGATION_IN_PROGRESS:
                break;
            case IRRIGATION_TERMINATED:
                led_strip_state =LIGHT_TERMINATED;
                break;
        }
        break;
    case LIGHT_TERMINATED:
        switch(irrigation_state)
        {
            case IRRIGATION_OFF:
                led_strip_state = LIGHT_SUSTAIN;
                break; 
            case IRRIGATION_IN_PROGRESS:
                led_strip_state = LIGHT_IN_PROGRESS;
                break;
            default:
            case IRRIGATION_TERMINATED:
                break;                   
        }
        break;
    case LIGHT_SUSTAIN:
        switch(irrigation_state)
        {
            default:
            case IRRIGATION_OFF:
                break;
            case IRRIGATION_IN_PROGRESS:
                led_strip_state = LIGHT_IN_PROGRESS;
                break;
            case IRRIGATION_TERMINATED:
                led_strip_state = LIGHT_TERMINATED;
                break;                                
        }
        break;
    default:
        led_strip_state = LIGHT_DEFAULT;
        break;

    }

    // set led pattern based on current state
    switch(led_strip_state)
    {
        default:
        case LIGHT_DEFAULT:
            set_led_strips(cfg->led_pattern, cfg->led_speed);  
            break;
        case LIGHT_IN_PROGRESS:
            //set_led_pattern(cfg->led_pattern_when_irrigation_active);
            set_led_strips(cfg->led_pattern_when_irrigation_active, cfg->led_speed);
            break;
        case LIGHT_TERMINATED:
            //set_led_pattern(cfg->led_pattern_when_irrigation_usurped);
            set_led_strips(cfg->led_pattern_when_irrigation_terminated, cfg->led_speed);            
            break;
        case LIGHT_SUSTAIN:
            // check if we are starting a sustain period
            if (sustain_start == -1)
            {
                if(!get_mow_local_tz(&sustain_start))
                {
                    // set the end of the sustain period
                    sustain_end = sustain_start + cfg->led_sustain_duration;
                }           
            }
            
            // check if we are ending a sustain period
            if(!get_mow_local_tz(&mow))
            {
                if (!mow_between(mow, sustain_start, sustain_end))
                {
                    led_strip_state = LIGHT_DEFAULT;
                    //set_led_pattern(cfg->led_pattern);
                    set_led_strips(cfg->led_pattern, cfg->led_speed);                      
                    sustain_start = -1;     
                    sustain_end = -1;                                     
                }
            }                   
            break;
    }

    return(err);
}



/*!
 * \brief Check if we should terminate irrigation due to weather
 * 
 * \param[in] irrigation_state  0 irrigation off, 1 irrigation in progress, 2 irrigation usurped
 * \return true or false
 */
bool terminate_irrigation_due_to_weather (void)
{
    int terminate_irrigation = false;
    int wind_speed = 0;
    int rain_day = 0;
    int rain_week = 0; 
    int soil_moisture = 0;
    int outside_temperature = 0;
    long temp;
    char reason[100];
    int reason_index = 0;
    int input_wind_speed = 0;

    // do nothing if weather station is not enabled
    if (!cfg->weather_station_enable)
    {
        return(false);
    }

    if (cfg->anemometer_remote_enable)
    {
        input_wind_speed = app_web.anemometer_wind_speed;
    }
    else
    {
        input_wind_speed = app_web.wind_speed;
    }

    //TODO -- ignore missing measurements (e.g set to threshold if value unknown)

    // convert current measurements to archaic units if necessary
    switch(sys->use_archaic_units)
    {
    case true:
        wind_speed = (input_wind_speed*3281 + 500)/1000;               // feet per second
        rain_week = (10*app_web.trailing_seven_days_rain + 127)/254;       // inches
        rain_day = (10*app_web.daily_rain + 127)/254;                      // inches
        soil_moisture = app_web.soil_moisture[0];                          // percentage    
        outside_temperature = ((app_web.outside_temperature - 320)*5)/9;   // Fahrenheit 
        printf("TERMINATE condition using temperature = %d\n", outside_temperature);   // TODO:  check scaling / Is it already in F?
        break;
        
    default:
    case false:
        wind_speed = input_wind_speed;                    // m/s
        rain_week = app_web.trailing_seven_days_rain;         // mm   
        rain_day = app_web.daily_rain;                        // mm      
        soil_moisture = app_web.soil_moisture[0];             // percentage
        outside_temperature = app_web.outside_temperature;    // Celsius
        break;
    } 

    // check if we should terminate irrigation due to weather
    if ((wind_speed > cfg->wind_threshold)                ||
        (rain_day > cfg->rain_day_threshold)              ||
        (rain_week  > cfg->rain_week_threshold)           ||     
        (soil_moisture > cfg->soil_moisture_threshold[0]) ||
        (outside_temperature > cfg->outside_temperature_threshold))                   
    {
        terminate_irrigation = true;

        switch(sys->use_archaic_units)
        {
        case true:
            temp = (app_web.outside_temperature*9)/5 + 320;
            //send_syslog_message("usurper", "Irrigation terminated due to weather.  Wind speed = %d.%d ft/s Daily rain = %d.%d inches 7-day rain = %d.%d inches Soil Moisture = %d%% Temperature = %c%ld.%ld",
            //    wind_speed/10, wind_speed%10, rain_day/10, rain_day%10, rain_week/10, rain_week%10, app_web.soil_moisture[0], temp<0?'-':' ', abs(temp)/10, abs(temp%10));

            reason[0] = 0;
            reason_index = 0;

            snprintf(reason+reason_index, sizeof(reason) - reason_index, "Irrigation terminated because: ");
            reason_index = strlen(reason);

            if (wind_speed > cfg->wind_threshold)
            {
                snprintf(reason+reason_index, sizeof(reason) - reason_index, "Wind speed = %d.%d ft//s", wind_speed/10, wind_speed%10);
                reason_index = strlen(reason);
            } 
            
            if (rain_day > cfg->rain_day_threshold)
            {
                snprintf(reason+reason_index, sizeof(reason) - reason_index, "Daily rain = %d.%d inches", rain_day/10, rain_day%10);
                reason_index = strlen(reason);
            }

            if (rain_week  > cfg->rain_week_threshold) 
            {
                snprintf(reason+reason_index, sizeof(reason) - reason_index, "7-day rain = %d.%d inches", rain_week/10, rain_week%10);
                reason_index = strlen(reason);
            }

            if (soil_moisture > cfg->soil_moisture_threshold[0])
            {
                snprintf(reason+reason_index, sizeof(reason) - reason_index, "Soil Moisture = %d%%", app_web.soil_moisture[0]);
                reason_index = strlen(reason);
            }

            if (outside_temperature > cfg->outside_temperature_threshold)
            {
                snprintf(reason+reason_index, sizeof(reason) - reason_index, "Temperature = %c%ld.%ld F", temp<0?'-':' ', abs(temp)/10, abs(temp%10)); 
                reason_index = strlen(reason);
            }

            send_syslog_message("usurper", "%s",reason);

            break;            
        default:
        case false:
            // send_syslog_message("usurper", "Irrigation terminated due to weather.  Wind speed = %d.%d m/s Daily rain = %d.%d mm 7-day rain = %d.%d mm Soil Moisture = %d%% Temperature = %c%d.%d",
            //     wind_speed/10, wind_speed%10, rain_day/10, rain_day%10, rain_week/10, rain_week%10, app_web.soil_moisture[0], app_web.outside_temperature<0?'-':' ', abs(app_web.outside_temperature/10), abs(app_web.outside_temperature%10));

            reason[0] = 0;
            reason_index = 0;

            snprintf(reason+reason_index, sizeof(reason) - reason_index, "Irrigation terminated because: ");
            reason_index = strlen(reason);

            if (wind_speed > cfg->wind_threshold)
            {
                snprintf(reason+reason_index, sizeof(reason) - reason_index, "Wind speed = %d.%d m/s", wind_speed/10, wind_speed%10);
                reason_index = strlen(reason);
            } 
            
            if (rain_day > cfg->rain_day_threshold)
            {
                snprintf(reason+reason_index, sizeof(reason) - reason_index, "Daily rain = %d.%d mm", rain_day/10, rain_day%10);
                reason_index = strlen(reason);
            }

            if (rain_week  > cfg->rain_week_threshold) 
            {
                snprintf(reason+reason_index, sizeof(reason) - reason_index, "7-day rain = %d.%d mm", rain_week/10, rain_week%10);
                reason_index = strlen(reason);
            }

            if (soil_moisture > cfg->soil_moisture_threshold[0])
            {
                snprintf(reason+reason_index, sizeof(reason) - reason_index, "Soil Moisture = %d%%", app_web.soil_moisture[0]);
                reason_index = strlen(reason);
            }

            if (outside_temperature > cfg->outside_temperature_threshold)
            {
                snprintf(reason+reason_index, sizeof(reason) - reason_index, "Temperature = %c%ld.%ld C", temp<0?'-':' ', abs(temp)/10, abs(temp%10)); 
                reason_index = strlen(reason);
            }

            send_syslog_message("usurper", "%s",reason);                
            break;
        }         
        get_timestamp(app_web.last_usurped_timestring, sizeof(app_web.last_usurped_timestring), false, true);                 
    }

    return(terminate_irrigation);
}        


/*!
 * \brief Monitor schedule to detect changes affecting active irrigation
 * 
 * \param[in] reset  true = start new monitoring period, false = report on existing period
 * \return 0 no change, non-zero schedule changed
 */
int schedule_change_affecting_active_irrigation(int start_mow, int end_mow, bool reset)
{
    static int irrigation_start_mow = -1;
    static int irrigation_end_mow = -1; 
    int err = 0;

    if (reset)
    {
        irrigation_start_mow = start_mow;
        irrigation_end_mow = end_mow;
    }

    if ((start_mow != irrigation_start_mow) || (end_mow != irrigation_end_mow))
    {
        err = 1;

        printf("SCHEDULE ALTERATION DETECTED!\n");
        // irrigation_start_mow = -1;
        // irrigation_end_mow = -1; 
    }

    return(err);
}

/*!
 * \brief Send current weather info to syslog server
 * 
 * \return 0 on success, non-zero on failure
 */
int syslog_report_weather (void)
{
    int outside_temp = 0;
    int wind_speed = 0;
    int rain_day = 0;
    int rain_week = 0; 
    int soil_moisture = 0;
    static int previous_outside_temp = 0;
    static int previous_wind_speed = 0;
    static int previous_rain_day = 0;
    static int previous_rain_week = 0;  
    static int previous_soil_moisture = 0;        
    int input_wind_speed = 0;

    if (cfg->anemometer_remote_enable)
    {
        input_wind_speed = app_web.anemometer_wind_speed;
    }
    else
    {
        input_wind_speed = app_web.wind_speed;
    }
    // convert current measurements to archaic units if necessary
    switch(sys->use_archaic_units)
    {
    case true:
        outside_temp = (app_web.outside_temperature*9)/5 + 320;     // Fahrenheit
        wind_speed = (input_wind_speed*3281 + 500)/1000;        // feet per second
        rain_week = (10*app_web.weekly_rain + 127)/254;             // inches
        rain_day = (10*app_web.daily_rain + 127)/254;               // inches
        soil_moisture = app_web.soil_moisture[0];                   // percentage
        break;
        
    default:
    case false:
        outside_temp = app_web.outside_temperature;                 // Celcius
        wind_speed = input_wind_speed;                          // m/s
        rain_week = app_web.weekly_rain;                            // mm   
        rain_day = app_web.daily_rain;                              // mm
        soil_moisture = app_web.soil_moisture[0];                   // percentage        
        break;
    } 

    // check if anything changed since last message was sent
    // note: necessary due to different resolution of archaic units e.g. a 1 mm change may result in no change when measured in tenths of an inch
    if ((outside_temp != previous_outside_temp) ||
        (wind_speed != previous_wind_speed)     ||
        (rain_day != previous_rain_day)         ||
        (rain_week != previous_rain_week)       ||
        (soil_moisture != previous_soil_moisture))
    {
        // remember what we log
        previous_outside_temp = outside_temp;
        previous_wind_speed = wind_speed;
        previous_rain_day = rain_day;
        previous_rain_week =  rain_week;
        previous_soil_moisture = soil_moisture;  

        switch(sys->use_archaic_units)
        {
        case true:
            send_syslog_message("usurper", "Temperature = %d.%d F Wind speed = %d.%d ft/s Daily rain = %d.%d inches Weekly rain = %d.%d inches Soil Moisture = %d%%",
                outside_temp/10, abs(outside_temp%10), wind_speed/10, wind_speed%10, rain_day/10, rain_day%10, rain_week/10, rain_week%10, app_web.soil_moisture[0]);
            break;            
        default:
        case false:
            send_syslog_message("usurper", "Temperature = %d.%d C Wind speed = %d.%d m/s Daily rain = %d.%d mm Weekly rain = %d.%d mm Soil Moisture = %d%%",
                outside_temp/10, abs(outside_temp%10), wind_speed/10, wind_speed%10, rain_day/10, rain_day%10, rain_week/10, rain_week%10, app_web.soil_moisture[0]);
            break;
        }  
    }   

    return(0);
}

/*!
 * \brief Set the state of all LED strips -- both local and remote
 * 
 * \return 0 on success, non-zero on failure
 */
int set_led_strips(int pattern, int speed)
{
    set_led_pattern_remote(pattern);
    set_led_speed_remote(speed);    
    set_led_pattern_local(pattern);
    set_led_speed_local(speed);

    return(0);
}

/*!
 * \brief Temporary override of schedule to directly control an irrigation  relay
 * 
 * \return nothing
 */
void irrigation_relay_override(void)
{
    int i = 0;
    int zone = 0;

    if (app_web.irrigation_override_enable)
    {
        // make local copy to avoid corruption by another task TODO: proper intertask communication
        zone = test_zone;
        CLIP(zone, 0, cfg->zone_max-1);

        if (zone < cfg->zone_max)
        {
            // turn off all relays except desired zone        
            for (i=0; i<16; i++)
            {
                if ((i != zone) && gpio_valid(cfg->zone_gpio[i]))
                {
                    gpio_put(cfg->zone_gpio[i], cfg->relay_normally_open?0:1);
                    if (i < 8)  // MQTT currently only handles up to 8 relays
                    {
                        app_web.rmtsw_relay_desired_state[i] = false; 
                    }
                }
            }

            SLEEP_MS(1000);

            // turn on relay for desired zone
            if ((zone >= 0) && (zone < cfg->zone_max) && gpio_valid(cfg->zone_gpio[zone]))
            {
                gpio_put(cfg->zone_gpio[zone], cfg->relay_normally_open?1:0);
                app_web.rmtsw_relay_desired_state[zone] = true;
                mqttsu_relay_refresh();   
                
                if ((test_duration_sec > 0) && (test_duration_sec < OVERRIDE_DURATION_MAX))
                {
                    printf("Testing Zone %d for %d seconds\n", zone+1, test_duration_sec);
                    snprintf(app_web.status_message, sizeof(app_web.status_message), "Zone %d test in progress for %d seconds", zone+1, test_duration_sec); 
                    ulTaskNotifyTakeIndexed(0, pdTRUE, pdMS_TO_TICKS(test_duration_sec*1000));                          
                }
            }
            else
            {
                printf("Invalid configuration for zone %d\n", zone+1);
            }
        }

        if (test_zone == -1 )
        {
            snprintf(app_web.status_message, sizeof(app_web.status_message), "Irrigation test stopped");
            printf("%s\n", app_web.status_message);

            for (i=0; i<8; i++)
            {
                app_web.rmtsw_relay_desired_state[i] = false; 
            }
            mqttsu_relay_refresh(); 
        } 
        else if (zone == test_zone)
        {
            if ((test_duration_sec > 0) && (test_duration_sec < OVERRIDE_DURATION_MAX))
            {            
                snprintf(app_web.status_message, sizeof(app_web.status_message), "Irrigation test completed");
                printf("%s\n", app_web.status_message);
                
                for (i=0; i<8; i++)
                {
                    app_web.rmtsw_relay_desired_state[i] = false; 
                }
                mqttsu_relay_refresh();          
                
                app_web.irrigation_override_enable = 0;
                zone = -1;
            }
        }
        else
        {
            zone = test_zone;
            if ((test_duration_sec > 0) && (test_duration_sec < OVERRIDE_DURATION_MAX))
            {             
                snprintf(app_web.status_message, sizeof(app_web.status_message), "Irrigation test altered to use Zone %d", zone+1);
                printf("%s\n", app_web.status_message);

                for (i=0; i<8; i++)
                {
                    app_web.rmtsw_relay_desired_state[i] = false; 
                }
                            
                app_web.rmtsw_relay_desired_state[zone] = true; 
                mqttsu_relay_refresh();                 
            }
        }
    }

    return;
}

/*!
 * \brief Set irrigation test zone
 * 
 * \return nothing
 */
void set_irrigation_relay_test_zone(int zone, int duration_sec)
{
    CLIP(zone, -1, cfg->zone_max);
    CLIP(duration_sec, -1, OVERRIDE_DURATION_MAX);

    test_zone = zone;
    test_duration_sec = duration_sec;
}

/*!
 * \brief Get irrigation test zone
 * 
 * \return test zone 0 to 15 or -1 if no test active
 */
int get_irrigation_relay_test_zone(void)
{
    return(test_zone);
}

//bool gpio_conflict(int *gpio_list, int len)

/*!
 * \brief Set irrigation test zone
 * 
 * \return nothing
 */
void sanitize_irrigation_relay_gpio_set(void)
{
    int zone;
    int new_gpio_set[16];

    CLIP(cfg->zone_max, 0, 15);

    // empty new set
    memset(new_gpio_set, -1, sizeof(new_gpio_set));

    // incrementally add gpio settings from the config to the new set
    for(zone=0; zone < cfg->zone_max; zone++)
    {
        new_gpio_set[zone] = cfg->zone_gpio[zone];

        // test for a conflict due to the most recently added gpio
        if (gpio_conflict(new_gpio_set, zone+1))
        {
            // conflict occured change the gpio to invalid
            new_gpio_set[zone] = -1;
        }
    }

    // copy the sanitized list of gpios into the configuration
    for(zone=0; zone < cfg->zone_max; zone++)
    {
        cfg->zone_gpio[zone] = new_gpio_set[zone];
    }

    return;
}
