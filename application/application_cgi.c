/**
 * Copyright (c) 2024 NewmanIsTheStar
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

 #define _GNU_SOURCE
 
#include "lwip/apps/fs.h"
#include "lwip/sockets.h"
#include "FreeRTOS.h"
#include "task.h"
#include "utility.h"
#include "application_config.h"
#include "worker_tasks.h"
#include "pluto.h"
#include "system_web.h"
#include "application_web.h"
#include "shell.h"
#include "config.h"
#include "led_strip.h"
#include "calendar.h"
#include "weather.h"
#include "system_cgi.h"



extern APP_CONFIG_T config;
extern APP_WEB_VARIABLES_T app_web;
extern SYS_WEB_VARIABLES_T sys_web;
extern WORKER_TASK_T worker_tasks[];

//extern char current_calendar_web_page[50];
extern char *current_calendar_web_page;
static bool test_end_redirect = false;

// /*!
//  * \brief cgi handler   
//  *
//  * \param[in]  iIndex       index of cgi handler in cgi_handlers table
//  * \param[in]  iNumParams   number of parameters
//  * \param[in]  pcParam      parameter name
//  * \param[in]  pcValue      parameter value 
//  * 
//  * \return nothing
//  */
// const char * cgi_hello_wworld_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
// {
//     int i = 0;
//     //int whole_part = 0;
//     //int tenths_part = 0;
//     char *param = NULL;
//     char *value = NULL;
//     //int new_value = 0;

       
//     //dump_parameters(iIndex, iNumParams, pcParam, pcValue);

//     i = 0;
//     while (i < iNumParams)
//     {
//         param = pcParam[i];
//         value = pcValue[i];

//         if (param && value)
//         {
//             //printf("Parameter: %s has Value: %s\n", param, value);
//             if (strcasecmp("world", param) == 0)
//             {
//                 // Example 1: in this exmple we store the value of parameter x in the application configuration
//                 sscanf(value, "%s", cfg->hello_world_config_variable); 
//                 urldecode(cfg->hello_world_config_variable, cfg->hello_world_config_variable);
//                 if (strcasecmp(cfg->hello_world_config_variable, "Hello World") == 0)
//                 {
//                     snprintf(app_app_web.hello_world_web_variable, sizeof(app_app_web.hello_world_web_variable), "User entered the correct response: %s\n", cfg->hello_world_config_variable);
//                     printf("User entered the correct response: %s\n", cfg->hello_world_config_variable);
//                     shell_printf("User entered the correct response: %s\n", cfg->hello_world_config_variable);
                    
//                 }
//                 else
//                 {
//                     snprintf(app_app_web.hello_world_web_variable, sizeof(app_app_web.hello_world_web_variable), "User entered an incorrect response: %s\n", cfg->hello_world_config_variable);                   
//                     printf("User entered an incorrect response: %s\n", cfg->hello_world_config_variable);
//                     shell_printf("User entered an incorrect response: %s\n", cfg->hello_world_config_variable);
//                 }

//                 // Example 2: in this exmple we store the value of parameter x in the connection_state structure
//                 // this structure is passed to subsequent SSI / CGI function calls for this web page
//                 // thus enabling behavior to be altered based on prior user actions  
//                 sscanf(value, "%d", &(connection_state->hello_world_state_variable));                                 
//             }                 
//         }

//         i++;
//     }

//     // Send the next page back to the user
//     return "/hello_world_edit.shtml";
// }
/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_schedule_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    // Check if a request for SCHEDULE has been made (/schedule.cgi?schedule=x)
    if (strcmp(pcParam[0] , "schedule") == 0)
    {
        // Look at the argument to check if schedule is to be turned on (x=1) or off (x=0)
        if(strcmp(pcValue[0], "0") == 0)
            cfg->irrigation_enable = 0;
        else if(strcmp(pcValue[0], "1") == 0)
            cfg->irrigation_enable = 1;
    }
    
    // Send the index page back to the user
    config_changed();
    return "/index.shtml";
}

/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_weekday_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{   
    // OLD - based on sequential rows of handler table
    // CLIP(iIndex, 1, 7);
    // //toggle the state (assumes index 1-7 used in cgi_handlers[] for weekdays)
    // cfg->day_schedule_enable[iIndex-1] = !cfg->day_schedule_enable[iIndex-1];
    int day = 0;

    if ((iNumParams == 1) && (pcParam[0]!= NULL) && (strcasecmp("day", pcParam[0]) == 0))
    {
        day = pcValue[0][0] - '0';
        
        if ((day >=0) && (day < DAYS_IN_WEEK))
        {
            cfg->day_schedule_enable[day] = !cfg->day_schedule_enable[day];
            config_changed();
        }
    }

    // Send the current page back to the user
    return(current_calendar_web_page);
}


/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_inc_duration_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    
    if (iNumParams == 1)
    {
        if (pcParam[0]!= NULL)
        {
            if (pcParam[0][0] == 'x')
            {
                i = pcValue[0][0] - '0';
                //printf("INDEX = %d\n", i);
            }
        }
    }

    CLIP(i, 0, 6);

    cfg->zone_duration[0][i]++;

    // Send the next page back to the user
    config_changed();
    return(current_calendar_web_page);
}

/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_dec_duration_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    
    if (iNumParams == 1)
    {
        if (pcParam[0]!= NULL)
        {
            if (pcParam[0][0] == 'x')
            {
                i = pcValue[0][0] - '0';
                //printf("INDEX = %d\n", i);
            }
        }
    }

    CLIP(i, 0, 6);

    //toggle the state (assumes index 1-7 used in cgi_handlers[] for weekdays)
    if(cfg->zone_duration[0][i] > 0)
    {
        cfg->zone_duration[0][i]--;
    }

    // Send the next page back to the user
    config_changed();
    return(current_calendar_web_page);
}


/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_inc_hour_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    
    if (iNumParams == 1)
    {
        if (pcParam[0]!= NULL)
        {
            if (pcParam[0][0] == 'x')
            {
                i = pcValue[0][0] - '0';
                //printf("INDEX = %d\n", i);
            }
        }
    }

    CLIP(i, 0, 6);

    // add 60 minutes
    cfg->day_start[i] += 60;

    // wrap around at 24 hours
    if (cfg->day_start[i] >= (24*60))
    {
        cfg->day_start[i] -= (24*60);
    }

    // Send the next page back to the user
    config_changed();
    return(current_calendar_web_page);
}

/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_dec_hour_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    
    if (iNumParams == 1)
    {
        if (pcParam[0]!= NULL)
        {
            if (pcParam[0][0] == 'x')
            {
                i = pcValue[0][0] - '0';
                //printf("INDEX = %d\n", i);
            }
        }
    }

    CLIP(i, 0, 6);

    // add 60 minutes
    cfg->day_start[i] -= 60;

    // wrap around at 0 hours
    if (cfg->day_start[i] < 0)
    {
        cfg->day_start[i] += (24*60);
    }

    // Send the next page back to the user
    config_changed();
    return(current_calendar_web_page);
}

/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_inc_minute_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    int hour;
    int minute;
    
    if (iNumParams == 1)
    {
        if (pcParam[0]!= NULL)
        {
            if (pcParam[0][0] == 'x')
            {
                i = pcValue[0][0] - '0';
                //printf("INDEX = %d\n", i);
            }
        }
    }

    CLIP(i, 0, 6);

    // extract original hour and minute
    hour = cfg->day_start[i]/60;
    minute = cfg->day_start[i]%60;

    // add 1 minute
    minute++;

    // wrap at 60 minutes
    if (minute >= 60)
    {
        minute -=60;
    }

    // set adjusted minute, while retaining original hour
    cfg->day_start[i] = hour*60 + minute;

    // Send the next page back to the user
    config_changed();
    return(current_calendar_web_page);
}

/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_dec_minute_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    int hour;
    int minute;    
    
    if (iNumParams == 1)
    {
        if (pcParam[0]!= NULL)
        {
            if (pcParam[0][0] == 'x')
            {
                i = pcValue[0][0] - '0';
                //printf("INDEX = %d\n", i);
            }
        }
    }

    CLIP(i, 0, 6);

    // extract original hour and minute
    hour = cfg->day_start[i]/60;
    minute = cfg->day_start[i]%60;

    // subtract 1 minute
    minute--;

    // wrap at 0 minutes
    if (minute < 0)
    {
        minute +=60;
    }

    // set adjusted minute, while retaining original hour
    cfg->day_start[i] = hour*60 + minute;

    // Send the next page back to the user
    config_changed();
    return(current_calendar_web_page);
}




/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_ecowitt_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    char *param = NULL;
    char *value = NULL; 

    // despicable but necessary as we only receive parameter when checked
    cfg->weather_station_enable = 0;
       
    //dump_parameters(iIndex, iNumParams, pcParam, pcValue);
 
    i = 0;
    while (i < iNumParams)
    {
        param = pcParam[i];
        value = pcValue[i];

        if (param && value)
        {
            //printf("Parameter: %s has Value: %s\n", param, value);

            if (strcasecmp("wse", param) == 0)
            {
                if (value[0])
                {
                    cfg->weather_station_enable = 1;
                } 
                else
                {
                    cfg->weather_station_enable = 0;  // should never happen
                }                             
            } 

            if (strcasecmp("ecoip", param) == 0)
            {
                STRNCPY(cfg->weather_station_ip, value, sizeof(cfg->weather_station_ip));
            }

            if (strcasecmp("wkrn", param) == 0)
            {
                cfg->rain_week_threshold = get_int_with_tenths_from_string(value);  
            }

            if (strcasecmp("dyrn", param) == 0)
            {
                cfg->rain_day_threshold = get_int_with_tenths_from_string(value); 
            }

            if (strcasecmp("soilt1", param) == 0)
            {
                sscanf(value, "%d", &cfg->soil_moisture_threshold[0]); 
            }                                     
    
            if (strcasecmp("wndt", param) == 0)
            {
                cfg->wind_threshold = get_int_with_tenths_from_string(value);                
            }     

            if (strcasecmp("tempth", param) == 0)
            {
                cfg->outside_temperature_threshold= get_int_with_tenths_from_string(value);                
            }               
        }

        i++;
    }

    // Send the next page back to the user
    config_changed();
    return "/weather.shtml";
}




/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_led_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    char *param = NULL;
    char *value = NULL;
    int new_gpio = -1;

    cfg->use_led_strip_to_indicate_irrigation_status = 0;   
    cfg->led_rgbw = 0;   

    //dump_parameters(iIndex, iNumParams, pcParam, pcValue);

    i = 0;
    while (i < iNumParams)
    {
        param = pcParam[i];
        value = pcValue[i];

        if (param && value)
        {
            //printf("Parameter: %s has Value: %s\n", param, value);

            
            if (strcasecmp("lpat", param) == 0)
            {
                sscanf(value, "%d", &cfg->led_pattern);    

                set_led_pattern_local(cfg->led_pattern);         
            }

            if (strcasecmp("lspd", param) == 0)
            {
                sscanf(value, "%d", &cfg->led_speed);

                set_led_speed_local(cfg->led_speed);              
            }  

            if (strcasecmp("lpin", param) == 0)
            {
                sscanf(value, "%d", &cfg->led_pin);  
                
                if (!extract_int_from_string(value, &new_gpio))
                {
                    if (gpio_valid(new_gpio))
                    { 
                        cfg->led_pin = new_gpio; 
                    }
                    else
                    {
                        cfg->led_pin = -1;
                    } 
                }                  
            }

            if (strcasecmp("lrgbw", param) == 0)
            {
                if (value[0])
                {
                    cfg->led_rgbw = 1;
                } 
                else
                {
                    cfg->led_rgbw = 0;
                }                             
            }            

            if (strcasecmp("lnum", param) == 0)
            {
                sscanf(value, "%d", &cfg->led_number);             
            }  

            if (strcasecmp("lie", param) == 0)
            {
                if (value[0])
                {
                    cfg->use_led_strip_to_indicate_irrigation_status = 1;
                } 
                else
                {
                    cfg->use_led_strip_to_indicate_irrigation_status = 0;
                }                             
            }

            if (strcasecmp("lia", param) == 0)
            {
                sscanf(value, "%d", &cfg->led_pattern_when_irrigation_active);             
            }  

            if (strcasecmp("liu", param) == 0)
            {
                sscanf(value, "%d", &cfg->led_pattern_when_irrigation_terminated);             
            }  

            if (strcasecmp("lis", param) == 0)
            {
                sscanf(value, "%d", &cfg->led_sustain_duration);             
            }                          

        }

        i++;
    }


    // Send the next page back to the user
    config_changed();
    return "/addressable_led.shtml";
}


/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_portrait_schedule_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    //int whole_part = 0;
    //int tenths_part = 0;
    char *param = NULL;
    char *value = NULL;
    //int new_value = 0;
       
    //dump_parameters(iIndex, iNumParams, pcParam, pcValue);

    i = 0;
    while (i < iNumParams)
    {
        param = pcParam[i];
        value = pcValue[i];

        if (param && value)
        {
            //printf("Parameter: %s has Value: %s\n", param, value);

            if (strcasecmp("sunday", param) == 0)
            {
                cfg->day_schedule_enable[0] = 1;             
            }
            
            if (strcasecmp("strt1", param) == 0)
            {
                sscanf(value, "%d", &cfg->day_start[0]);             
            }

            if (strcasecmp("dur1", param) == 0)
            {
                sscanf(value, "%d", &cfg->day_duration[0]);             
            } 

            if (strcasecmp("monday", param) == 0)
            {
                cfg->day_schedule_enable[1] = 1;             
            }
            
            if (strcasecmp("strt2", param) == 0)
            {
                sscanf(value, "%d", &cfg->day_start[1]);             
            }

            if (strcasecmp("dur2", param) == 0)
            {
                sscanf(value, "%d", &cfg->day_duration[1]);             
            }              
        }

        i++;
    }


    // Send the next page back to the user
    config_changed();
    return "/portrait.shtml";
}

/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_day_schedule_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    //int whole_part = 0;
    //int tenths_part = 0;
    char *param = NULL;
    char *value = NULL;
    //int new_value = 0;
    int day = -1;
    int dur_zone = -1;
    int dur_day = -1;
    bool checked = false;
    int start_hour = -1;
    int start_minute = -1;
    int duration = -1;
    static char weekday_page[32] = "/index.shtml";
           
    //dump_parameters(iIndex, iNumParams, pcParam, pcValue);
    connection_state->redirect_url = "/index.shtml";

    i = 0;
    while (i < iNumParams)
    {
        param = pcParam[i];
        value = pcValue[i];

        if (param && value)
        {
            //printf("Parameter: %s has Value: %s\n", param, value);
            
            if (strcasecmp("day", param) == 0) 
            {
                sscanf(value, "%d", &day);   

                CLIP(day, 0, 6);
                sprintf(weekday_page, "/%s.shtml", day_name(day));    
                weekday_page[1] = tolower(weekday_page[1]); 
                connection_state->redirect_url = (char *)day_name(day);     
            }

            if (strcasecmp("currentday", param) == 0)
            {
                if (strcasecmp(value, "ON") == 0)
                {
                    checked = true;
                }         
            }
            
            if (strncasecmp("strt", param, 4) == 0)
            {
                sscanf(value, "%d%%3A%d", &start_hour, &start_minute); 
                sscanf(value, "%d+%%3A+%d", &start_hour, &start_minute);       

                CLIP(start_hour, 0, 23);
                CLIP(start_minute, 0, 59);      
            }

            if (strncasecmp("dur", param, 3) == 0)
            {
                sscanf(value, "%d", &duration);             
            } 

            sscanf(param, "z%dd%dd", &dur_zone, &dur_day);
            if ((dur_zone >= 1) && (dur_zone <= 8) && (dur_day >= 1) && (dur_day <= 7))
            {
                // adjust to zero base
                dur_zone--;
                dur_day--;

                sscanf(value, "%d", &cfg->zone_duration[dur_zone][dur_day]);  
            }             
        }

        i++;
    }

    if ((day >=0) && (day <=6))
    {
        //printf("got valid day = %d storing new schedule parameters\n", day);

        cfg->day_schedule_enable[day] = checked;
        if ((start_hour != -1) && (start_minute != -1)) cfg->day_start[day] = start_hour*60 + start_minute;
        if (duration != -1) cfg->day_duration[day] = duration;
    }
    else
    {
        sprintf(weekday_page, "/index.shtml");
        connection_state->redirect_url = "/index.shtml";
    }


    config_changed();


    // Send the current page back to the user
    //printf("Redirecting browser to : %s\n", weekday_page);
    connection_state->redirect_url = weekday_page;         
    return(weekday_page);

    //return "/index.shtml";
}

/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_mood_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    //int whole_part = 0;
    //int tenths_part = 0;
    char *param = NULL;
    char *value = NULL;
    //int new_value = 0;
    int red = -1;
    int green = -1;
    int blue = -1;
       
    //dump_parameters(iIndex, iNumParams, pcParam, pcValue);

    cfg->use_govee_to_indicate_irrigation_status = 0;

    i = 0;
    while (i < iNumParams)
    {
        param = pcParam[i];
        value = pcValue[i];

        if (param && value)
        {
            //printf("Parameter: %s has Value: %s\n", param, value);

            
            if (strcasecmp("gvea", param) == 0)
            {
                STRNCPY(cfg->govee_light_ip, value, sizeof(cfg->govee_light_ip));
            }  

            if (strcasecmp("gvee", param) == 0)
            {
                if (value[0])
                {
                    cfg->use_govee_to_indicate_irrigation_status = 1;
                } 
                else
                {
                    cfg->use_govee_to_indicate_irrigation_status = 0;
                }                             
            } 

            if (strcasecmp("gvei", param) == 0)
            {
                sscanf(value, "%d.%d.%d", &red, &green, &blue); 
                sscanf(value, "%d+.+%d+.+%d", &red, &green, &blue);   

                if ((red != -1) && (green != -1) && (blue != -1))
                {
                    cfg->govee_irrigation_active_red = CLIP(red, 0, 255);
                    cfg->govee_irrigation_active_green = CLIP(green, 0, 255);
                    cfg->govee_irrigation_active_blue = CLIP(blue, 0, 255);                                         
                }          
            }

            if (strcasecmp("gveu", param) == 0)
            {
                sscanf(value, "%d.%d.%d", &red, &green, &blue); 
                sscanf(value, "%d+.+%d+.+%d", &red, &green, &blue);   

                if ((red != -1) && (green != -1) && (blue != -1))
                {
                    cfg->govee_irrigation_usurped_red = CLIP(red, 0, 255);
                    cfg->govee_irrigation_usurped_green = CLIP(green, 0, 255);
                    cfg->govee_irrigation_usurped_blue = CLIP(blue, 0, 255);                                         
                }          
            }            

            if (strcasecmp("gves", param) == 0)
            {
                sscanf(value, "%d", &cfg->govee_sustain_duration);             
            }   

        }

        i++;
    }


    // Send the next page back to the user
    config_changed();
    return "/moodlight.shtml";
}



    //TODO: need to add hook to call this code from system when units are changed
    // // set the default week long calendar page
    // set_calendar_html_page();  

    // // check for change in units
    // if (new_use_archaic_units != cfg->use_archaic_units)
    // {
    //     cfg->use_archaic_units = new_use_archaic_units;

    //     switch (new_use_archaic_units)
    //     {
    //         case false:  // convert from archaic units to SI
    //             cfg->wind_threshold = (1000*cfg->wind_threshold + 1641)/3281;
    //             cfg->rain_week_threshold = (254*cfg->rain_week_threshold + 5)/10;
    //             cfg->rain_day_threshold = (254*cfg->rain_day_threshold + 5)/10;
    //             cfg->outside_temperature_threshold = ((cfg->outside_temperature_threshold*9)/5) + 320;

    //         break;
    //         case true:   // convert from SI to archaic units
    //             cfg->wind_threshold = (cfg->wind_threshold*3281 + 500)/1000;
    //             cfg->rain_week_threshold = (10*cfg->rain_week_threshold + 127)/254;
    //             cfg->rain_day_threshold = (10*cfg->rain_day_threshold + 127)/254; 
    //             cfg->outside_temperature_threshold = ((cfg->outside_temperature_threshold - 320)*5)/9;                   
    //             break;
    //         default:
    //         break;
    //     }
    // }     




/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_remote_led_strips(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    char *param = NULL;
    char *value = NULL;
       
    //dump_parameters(iIndex, iNumParams, pcParam, pcValue);

    // set off by default
    cfg->led_strip_remote_enable  = 0; 

    i = 0;
    while (i < iNumParams)
    {
        param = pcParam[i];
        value = pcValue[i];

        if (param && value)
        {
            //printf("Parameter: %s has Value: %s\n", param, value);

            if (strcasecmp("rsadr1", param) == 0)
            {
                STRNCPY(cfg->led_strip_remote_ip[0], value, sizeof(cfg->led_strip_remote_ip[0]));
            }
            if (strcasecmp("rsadr2", param) == 0)
            {
                STRNCPY(cfg->led_strip_remote_ip[1], value, sizeof(cfg->led_strip_remote_ip[1]));
            }
            if (strcasecmp("rsadr3", param) == 0)
            {
                STRNCPY(cfg->led_strip_remote_ip[2], value, sizeof(cfg->led_strip_remote_ip[2]));
            }
            if (strcasecmp("rsadr4", param) == 0)
            {
                STRNCPY(cfg->led_strip_remote_ip[3], value, sizeof(cfg->led_strip_remote_ip[3]));
            }
            if (strcasecmp("rsadr5", param) == 0)
            {
                STRNCPY(cfg->led_strip_remote_ip[4], value, sizeof(cfg->led_strip_remote_ip[4]));
            }
            if (strcasecmp("rsadr6", param) == 0)
            {
                STRNCPY(cfg->led_strip_remote_ip[5], value, sizeof(cfg->led_strip_remote_ip[5]));
            }
            
            if (strcasecmp("rse", param) == 0)
            {
                if (value[0])
                {
                    cfg->led_strip_remote_enable = 1;
                } 
                else
                {
                    cfg->led_strip_remote_enable = 0;  // this should never happen, since the parameter is only passed if "on"
                }   
            } 
        }

        i++;
    }

    // Send the next page back to the user
    config_changed();
    return "/remote_led_strips.shtml";
}



/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_relay_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    char *param = NULL;
    char *value = NULL;
    int new_relay_normally_open = 0; 
    int new_irrigation_override_enable = 0;      
    int new_gpio = 0;
    int gpio_zone = -1;  
    int new_zone_max = 0;
    bool relay_gpio_altered = false;
       
    //dump_parameters(iIndex, iNumParams, pcParam, pcValue);
 
    i = 0;
    while (i < iNumParams)
    {
        param = pcParam[i];
        value = pcValue[i];

        if (param && value)
        {
            //printf("Parameter: %s has Value: %s\n", param, value);  

            if (strcasecmp("rly", param) == 0)
            {
                if (value[0])
                {
                    new_relay_normally_open = 1;
                } 
                else
                {
                    new_relay_normally_open = 0;  // this should never happen, since the parameter is only passed if "on"
                }   
            }

            if (strcasecmp("gpio", param) == 0)
            {
                if (!extract_int_from_string(value, &new_gpio))
                {
                    if (!initialize_relay_gpio(new_gpio))
                    {
                        gpio_put(new_gpio, cfg->relay_normally_open?0:1); 
                        cfg->gpio_number = new_gpio; 
                    } 
                }                               
            } 

            sscanf(param, "z%dgpio", &gpio_zone);
            if ((gpio_zone >= 1) && (gpio_zone <= 8))
            {
                // adjust to zero base
                gpio_zone--;

                //sscanf(value, "%d", &cfg->zone_gpio[gpio_zone]);

                if (!extract_int_from_string(value, &new_gpio))
                {
                    if (gpio_valid(new_gpio))
                    { 
                        cfg->zone_gpio[gpio_zone] = new_gpio; 
                    }
                    else
                    {
                       cfg->zone_gpio[gpio_zone] = -1;
                    }
                    
                    relay_gpio_altered = true;
                }                
            }   

            if (strcasecmp("zmax", param) == 0)
            {
                sscanf(value, "%d", &new_zone_max);
                
                if ((new_zone_max > 0) && (new_zone_max <= 8))
                {
                    cfg->zone_max = new_zone_max;

                    //sanitize_irrigation_relay_gpio_set();
                    relay_gpio_altered = true; 
                }                           
            }

            if (strcasecmp("irgnow", param) == 0)
            {
                if (value[0])
                {
                    new_irrigation_override_enable = 1;
                } 
                else
                {
                    new_irrigation_override_enable = 0;  // this should never happen, since the parameter is only passed if "on"
                }   

                if (value[0] && !app_web.irrigation_override_enable)
                {
                    app_web.irrigation_override_enable = 1;
                    snprintf(app_web.status_message, sizeof(app_web.status_message), "Preparing for irrigation test");
                } 
            }
        }
        i++;
    }

    // handle normally open checkbox
    if (cfg->relay_normally_open != new_relay_normally_open)
    {
        cfg->relay_normally_open = new_relay_normally_open;
    }

    // handle irrigation test checkbox
    if (app_web.irrigation_override_enable != new_irrigation_override_enable)
    {
        app_web.irrigation_override_enable = new_irrigation_override_enable;

        if (app_web.irrigation_override_enable == 1)
        {
           snprintf(app_web.status_message, sizeof(app_web.status_message), "Preparing for irrigation test"); 
        }
        else
        {
           snprintf(app_web.status_message, sizeof(app_web.status_message), "Irrigation test terminated");  
        }
    }    

    // normally open must be used in controller mode
    if (sys->personality == SPRINKLER_CONTROLLER)
    {
        cfg->relay_normally_open = 1;
    }

    if (relay_gpio_altered)
    {
        sanitize_irrigation_relay_gpio_set();
    }

    config_changed();

    // Send the next page back to the user
    if (sys->personality == SPRINKLER_CONTROLLER)
    {
        if (!app_web.irrigation_override_enable)
        {
            connection_state->redirect_url = "/z_relay.shtml";    
            return "/z_relay.shtml";
        }
        else
        {
            connection_state->redirect_url = "/z_relay_test.shtml";
            return "/z_relay_test.shtml";
        }
    }
    else
    {
        connection_state->redirect_url = "/relay.shtml";
        return "/relay.shtml";
    }
}




/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_relay_test_stop_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    //TODO: proper intertask communication
    snprintf(app_web.status_message, sizeof(app_web.status_message), "Irrigation test terminated");  
    app_web.irrigation_override_enable = 0;
    set_irrigation_relay_test_zone(-1, -1);    
    test_end_redirect = false;
    xTaskNotifyGiveIndexed(worker_tasks[0].task_handle, 0);
               
    // Send the next page back to the user
    if (sys->personality == SPRINKLER_CONTROLLER)
    {
        if (!app_web.irrigation_override_enable)
        {
            connection_state->redirect_url = "/index.shtml";   
            return "/index.shtml";
        }
        else
        {
            connection_state->redirect_url = "/z_relay_test.shtml";
            return "/z_relay_test.shtml";
        }
    }
    else
    {
        connection_state->redirect_url = "/index.shtml";
        return "/index.shtml";
    }
}

/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_relay_test_start_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int zone = -1;
    bool start_test = false;
    char *next_page_url = "/index.shtml";
    static int last_zone = -1;

    connection_state->redirect_url = "/index.shtml";

    if (iNumParams == 1)
    {
        // get zone parameter sent by browser
        if (pcParam[0]!= NULL)
        {
            if (pcParam[0][0] == 'x')
            {
                zone = pcValue[0][0] - '0';
                CLIP(zone, 0, cfg->zone_max);
            }
        }

        // check if we have a valid zone
        if ((zone >=0) && (zone <cfg->zone_max))
        {
            // check if test in progress
            if (app_web.irrigation_override_enable)
            {
                // check if test zone altered
                if (zone != get_irrigation_relay_test_zone())
                {
                    snprintf(app_web.status_message, sizeof(app_web.status_message), "Changing irrigation test to Zone %d", zone+1);
                    start_test = true; 
                }
                else
                {
                    // presume this is a browser page refresh during running test
                    connection_state->redirect_url = "/z_relay_test.shtml";
                    next_page_url = "/z_relay_test.shtml";
                }
            } 
            else 
            {
                // check if a test just ended
                if (test_end_redirect && (zone == last_zone))
                {
                    // redirect browser to main page to avoid refresh restarting the test
                    test_end_redirect = false;
                    printf("Redirecting to index due to test end.  zone = %d get_zone = %d\n", zone, get_irrigation_relay_test_zone());
                }
                else
                {
                    snprintf(app_web.status_message, sizeof(app_web.status_message), "Starting irrigation test for Zone %d", zone+1); 
                    start_test = true; 
                }
            }

            // initiate irrigation test
            if (start_test)
            {
                printf("%s\n", app_web.status_message);        
                set_irrigation_relay_test_zone(zone, 60);
                app_web.irrigation_override_enable = 1;
                test_end_redirect = true;
                last_zone = zone;

                xTaskNotifyGiveIndexed(worker_tasks[0].task_handle, 0);
                
                connection_state->redirect_url = "/z_relay_test.shtml";
                next_page_url = "/z_relay_test.shtml";
            }
        }
    }

    return(next_page_url);
}


/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_led_pattern_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    char *param = NULL;
    char *value = NULL;
    int new_pattern = -1;
    static int pattern_type = -1;
    bool pattern_set = false;
       
    //dump_parameters(iIndex, iNumParams, pcParam, pcValue);

    i = 0;
    while (i < iNumParams)
    {
        param = pcParam[i];
        value = pcValue[i];

        if (param && value)
        {
            printf("Parameter: %s has Value: %s\n", param, value);

            if (strcasecmp("ledp", param) == 0)
            {
                new_pattern = pcValue[0][0] - '0'; 
                CLIP(new_pattern, 0, 7);           
            } 

            if (strcasecmp("p", param) == 0)
            {
                pattern_type = pcValue[0][0] - '0'; 
                CLIP(pattern_type, -1, 3);           
            }                                                                   
        }

        i++;
    }

    if ((new_pattern >= 0) && (new_pattern <= 8))
    {
        printf("got a valid new pattern\n");

        switch(pattern_type)
        {
        case 0:
            printf("acitve pattern = %d\n", new_pattern);
            cfg->led_pattern_when_irrigation_active = new_pattern;
            pattern_set = true;
            break;
        case 1:
            printf("skipped pattern = %d\n", new_pattern);
            cfg->led_pattern_when_irrigation_terminated = new_pattern;
            pattern_set = true;            
            break;
        case 2:
            printf("default pattern = %d\n", new_pattern);
            cfg->led_pattern = new_pattern;
            pattern_set = true;            
            break;
        default:
            printf("pattern type not established\n");
            break;
        }        
    }

    if (pattern_set)
    {
        pattern_type = -1;
        config_changed();
        connection_state->redirect_url = "/addressable_led.shtml";
        return "/addressable_led.shtml";
    }
    else
    {
        connection_state->redirect_url = "/led_pattern.shtml";
        return "/led_pattern.shtml";
    }
}

/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_led_strip_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    char *param = NULL;
    char *value = NULL;


    cfg->led_rgbw = 0;       

    //dump_parameters(iIndex, iNumParams, pcParam, pcValue);

    i = 0;
    while (i < iNumParams)
    {
        param = pcParam[i];
        value = pcValue[i];

        if (param && value)
        {
            //printf("Parameter: %s has Value: %s\n", param, value); 

            if (strcasecmp("lpin", param) == 0)
            {
                sscanf(value, "%d", &cfg->led_pin);             
            }

            if (strcasecmp("lrgbw", param) == 0)
            {
                if (value[0])
                {
                    cfg->led_rgbw = 1;
                } 
                else
                {
                    cfg->led_rgbw = 0;
                }                             
            }   

            if (strcasecmp("lnum", param) == 0)
            {
                sscanf(value, "%d", &cfg->led_number);             
            }                         
        }

        i++;
    }


    // Send the next page back to the user
    config_changed();
    return "/led_strip.shtml";
}

/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_setpoints_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    char *param = NULL;
    char *value = NULL;
    int new_relay_normally_open = 0; 
    //int new_irrigation_test_enable = 0;      
    int new_gpio = 0;
    int setpoint_number = -1;  
    int setpoint_index = -1;
    int new_zone_max = 0;
    int len = 0;
       
    dump_parameters(iIndex, iNumParams, pcParam, pcValue);
 
    i = 0;
    while (i < iNumParams)
    {
        param = pcParam[i];
        value = pcValue[i];

        if (param && value)
        {
            printf("Parameter: %s has Value: %s\n", param, value);  

            // len = strlen(param);
            // if ((len > 5) && (param[len-1] == 'e') && (param[len-2] == 'm') && (param[len-3] == 'n'))
            // {
            //     setpoint_number = -1;
            //     sscanf(param, "sp%dnme", &setpoint_number);
            //     if ((setpoint_number >= 1) && (setpoint_number <= 12))
            //     {
            //         // adjust to zero base
            //         setpoint_number--;

            //         sscanf(value, "%s", &(cfg->setpoint_name[setpoint_number]));  
            //         printf("after scanf spn[%d] = %s\n", setpoint_number, cfg->setpoint_name[setpoint_number]);
            //     } 
            // }

            // len = strlen(param);
            // if ((len > 5) && (param[len-1] == 'p') && (param[len-2] == 'm') && (param[len-3] == 't'))
            // {            
            //     setpoint_number = -1;
            //     sscanf(param, "sp%dtmp", &setpoint_number);
            //     if ((setpoint_number >= 1) && (setpoint_number <= 12))
            //     {
            //         // adjust to zero base
            //         setpoint_number--;

            //         sscanf(value, "%d", &(cfg->setpoint_temperaturex10[setpoint_number]));  
            //         printf("after scanf spt[%d] = %d\n", setpoint_number, cfg->setpoint_temperaturex10[setpoint_number]);
            //     }
            // }             

        }
        i++;
    }

    config_changed();

    // Send the next page back to the user
    return "/ts_setpoints.shtml";
    
}

/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_periods_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    char *param = NULL;
    char *value = NULL;
    int new_relay_normally_open = 0; 
    //int new_irrigation_test_enable = 0;      
    int new_gpio = 0;
    int period_number = -1;  
    int setpoint_index = -1;
    int new_zone_max = 0;
    int len = 0;
       
    dump_parameters(iIndex, iNumParams, pcParam, pcValue);
 
    i = 0;
    while (i < iNumParams)
    {
        param = pcParam[i];
        value = pcValue[i];

        if (param && value)
        {
            printf("Parameter: %s has Value: %s\n", param, value);  

            len = strlen(param);
            if ((len > 4) && (param[len-1] == 't') && (param[len-2] == 's'))
            { 
                period_number = -1;
                sscanf(param, "ts%dst", &period_number);
                if ((period_number >= 1) && (period_number <= 12))
                {
                    // adjust to zero base
                    period_number--;

                    //sscanf(value, "%s", &cfg->setpoint_name[period_number]);
                    cfg->setpoint_start_mow[period_number] = string_to_mow(value, 32);

                }
            } 

            len = strlen(param);
            if ((len > 4) && (param[len-1] == 'n') && (param[len-2] == 'e'))
            { 
                period_number = -1;
                sscanf(param, "ts%den", &period_number);
                if ((period_number >= 1) && (period_number <= 12))
                {
                    // adjust to zero base
                    period_number--;

                    //sscanf(value, "%d", &cfg->setpoint_temperaturex10[period_number]); 
                    //cfg->thermostat_period_end_mow[period_number] = string_to_mow(value, 32); 
                    printf("CGI error - thermostat_period_end not longer supported\n");
                } 
            } 
            len = strlen(param);
            if ((len > 4) && (param[len-1] == 'n') && (param[len-2] == 'i'))
            { 
                period_number = -1;
                sscanf(param, "ts%din", &period_number);
                if ((period_number >= 1) && (period_number <= 12))
                {
                    // adjust to zero base
                    period_number--;

                    //sscanf(value, "%d", &(cfg->thermostat_period_setpoint_index[period_number])); 
                    printf("CGI error - thermostat_period_setpoint_index not longer supported\n"); 
                }
            }    
            len = strlen(param);
            if ((len > 4) && (param[len-1] == 'p') && (param[len-2] == 'm') && (param[len-2] == 't'))
            { 
                period_number = -1;
                sscanf(param, "ts%dtmp", &period_number);
                if ((period_number >= 0) && (period_number < NUM_ROWS(cfg->setpoint_temperaturex10)))
                {
                    // adjust to zero base
                    period_number--;

                    sscanf(value, "%d", &(cfg->setpoint_temperaturex10[period_number])); 
                    cfg->setpoint_temperaturex10[period_number] *=10; 
                }
            }                               

        }
        i++;
    }

    config_changed();

    // Send the next page back to the user
    return "/ts_periods.shtml";
    
}

/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_thermostat_schedule_change_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
#ifdef INCORPORATE_THERMOSTAT
    int i = 0;
    int j = 0;
    int key_mow = 0;
    int key_temp = 0;
    int key_heat_temp = 0;
    int key_cool_temp = 0;
    THERMOSTAT_MODE_T key_mode = HVAC_AUTO;
    char *param = NULL;
    char *value = NULL;
    int new_relay_normally_open = 0; 
    //int new_irrigation_test_enable = 0;      
    int new_gpio = 0;
    int period_number = -1;  
    int setpoint_index = -1;
    int new_zone_max = 0;
    int len = 0;
       
    printf("Got request to change schedule\n");

    dump_parameters(iIndex, iNumParams, pcParam, pcValue);
 
    i = 0;
    while (i < iNumParams)
    {
        param = pcParam[i];
        value = pcValue[i];

        if (param && value)
        {
            printf("Parameter: %s has Value: %s\n", param, value);  

            len = strlen(param);
            if ((len >= 1) && (param[0] == 'x'))
            { 
                sscanf(value, "%d", &(app_web.thermostat_period_row));
                CLIP(app_web.thermostat_period_row, 0, NUM_ROWS(cfg->setpoint_start_mow));  
            } 

            len = strlen(param);
            if ((len >= 4) && (param[0] == 't') && (param[1] == 'p') && (param[2] == 's') && (param[3] == 't'))
            {
                CLIP(app_web.thermostat_period_row, 0, NUM_ROWS(cfg->setpoint_start_mow)); 
                cfg->setpoint_start_mow[app_web.thermostat_period_row] = time_string_to_mow(value, 32, app_web.thermostat_day);
            } 

            len = strlen(param);
            if ((len >= 5) && (param[0] == 't') && (param[1] == 'p') && (param[2] == 't') && (param[3] == 'm') && (param[4] == 'p'))
            {
                CLIP(app_web.thermostat_period_row, 0, NUM_ROWS(cfg->setpoint_start_mow)); 

                if(isdigit(value[0]))
                {
                    sscanf(value, "%d", &(cfg->setpoint_temperaturex10[app_web.thermostat_period_row]));
                    cfg->setpoint_temperaturex10[app_web.thermostat_period_row] *= 10; 
                }

                if (cfg->setpoint_mode[app_web.thermostat_period_row] == HVAC_OFF)
                {
                    cfg->setpoint_temperaturex10[app_web.thermostat_period_row] = SETPOINT_TEMP_INVALID_OFF; 
                }

                if (cfg->setpoint_mode[app_web.thermostat_period_row] == HVAC_FAN_ONLY)
                {
                    cfg->setpoint_temperaturex10[app_web.thermostat_period_row] = SETPOINT_TEMP_INVALID_FAN; 
                }

            }   

            len = strlen(param);
            if ((len >= 5) && (param[0] == 't') && (param[1] == 'p') && (param[2] == 'h') && (param[3] == 't') && (param[4] == 'm') && (param[5] == 'p'))
            {
                CLIP(app_web.thermostat_period_row, 0, NUM_ROWS(cfg->setpoint_start_mow)); 

                if(isdigit(value[0]))
                {
                    sscanf(value, "%d", &(cfg->setpoint_heating_temperaturex10[app_web.thermostat_period_row]));
                    cfg->setpoint_heating_temperaturex10[app_web.thermostat_period_row] *= 10; 
                }

                if (cfg->setpoint_mode[app_web.thermostat_period_row] == HVAC_OFF)
                {
                    cfg->setpoint_heating_temperaturex10[app_web.thermostat_period_row] = SETPOINT_TEMP_INVALID_OFF; 
                }

                if (cfg->setpoint_mode[app_web.thermostat_period_row] == HVAC_FAN_ONLY)
                {
                    cfg->setpoint_heating_temperaturex10[app_web.thermostat_period_row] = SETPOINT_TEMP_INVALID_FAN; 
                }

            }  
            
            len = strlen(param);
            if ((len >= 5) && (param[0] == 't') && (param[1] == 'p') && (param[2] == 'c') && (param[3] == 't') && (param[4] == 'm') && (param[5] == 'p'))
            {
                CLIP(app_web.thermostat_period_row, 0, NUM_ROWS(cfg->setpoint_start_mow)); 

                if(isdigit(value[0]))
                {
                    sscanf(value, "%d", &(cfg->setpoint_cooling_temperaturex10[app_web.thermostat_period_row]));
                    cfg->setpoint_cooling_temperaturex10[app_web.thermostat_period_row] *= 10; 
                }

                if (cfg->setpoint_mode[app_web.thermostat_period_row] == HVAC_OFF)
                {
                    cfg->setpoint_cooling_temperaturex10[app_web.thermostat_period_row] = SETPOINT_TEMP_INVALID_OFF; 
                }

                if (cfg->setpoint_mode[app_web.thermostat_period_row] == HVAC_FAN_ONLY)
                {
                    cfg->setpoint_cooling_temperaturex10[app_web.thermostat_period_row] = SETPOINT_TEMP_INVALID_FAN; 
                }
            }              

            len = strlen(param);
            if ((len >= 4) && (param[0] == 't') && (param[1] == 'p') && (param[2] == 's') && (param[3] == 'm'))
            {
                CLIP(app_web.thermostat_period_row, 0, NUM_ROWS(cfg->setpoint_mode)); 
                sscanf(value, "%d", &(cfg->setpoint_mode[app_web.thermostat_period_row]));
                CLIP(cfg->setpoint_mode[app_web.thermostat_period_row], 0, NUM_HVAC_MODES-1);

                if (cfg->setpoint_mode[app_web.thermostat_period_row] == HVAC_OFF)
                {

                    cfg->setpoint_temperaturex10[app_web.thermostat_period_row] = SETPOINT_TEMP_INVALID_OFF; 
                }
                else
                {
                    switch(cfg->setpoint_temperaturex10[app_web.thermostat_period_row])
                    {
                    case SETPOINT_TEMP_INVALID_FAN:
                    case SETPOINT_TEMP_INVALID_OFF:
                    case SETPOINT_TEMP_UNDEFINED:
                        if (cfg->use_archaic_units)
                        {
                            cfg->setpoint_temperaturex10[app_web.thermostat_period_row] = SETPOINT_TEMP_DEFAULT_F;
                        }
                        else
                        {
                            cfg->setpoint_temperaturex10[app_web.thermostat_period_row] = SETPOINT_TEMP_DEFAULT_C;
                        }
                        break;
                    default:  // reject temps below absolute zero
                        if (cfg->use_archaic_units)
                        {
                            if (cfg->setpoint_temperaturex10[app_web.thermostat_period_row] < 4600)
                            {
                                cfg->setpoint_temperaturex10[app_web.thermostat_period_row] = SETPOINT_TEMP_DEFAULT_F;
                            }
                        }
                        else
                        {
                            if (cfg->setpoint_temperaturex10[app_web.thermostat_period_row] < 2800)
                            {                            
                                cfg->setpoint_temperaturex10[app_web.thermostat_period_row] = SETPOINT_TEMP_DEFAULT_C;
                            }
                        }                                            
                        break;
                    }
                }
            }  

            len = strlen(param);
            if ((len >= 3) && (param[0] == 'd') && (param[1] == 'a') && (param[2] == 'y'))
            { 
                sscanf(value, "%d", &(app_web.thermostat_day));
                CLIP(app_web.thermostat_day, 0, 6);  
            } 

            len = strlen(param);
            if ((len > 4) && (param[len-1] == 't') && (param[len-2] == 's'))
            { 
                period_number = -1;
                sscanf(param, "ts%dst", &period_number);
                if ((period_number >= 1) && (period_number <= NUM_ROWS(cfg->setpoint_start_mow)))
                {
                    // adjust to zero base
                    period_number--;

                    //sscanf(value, "%s", &cfg->setpoint_name[period_number]);
                    cfg->setpoint_start_mow[period_number] = string_to_mow(value, 32);

                }
            } 

            // len = strlen(param);
            // if ((len > 4) && (param[len-1] == 'n') && (param[len-2] == 'i'))
            // { 
            //     period_number = -1;
            //     sscanf(param, "ts%din", &period_number);
            //     if ((period_number >= 1) && (period_number <= NUM_ROWS(cfg->thermostat_period_setpoint_index)))
            //     {
            //         // adjust to zero base
            //         period_number--;

            //         sscanf(value, "%d", &(cfg->thermostat_period_setpoint_index[period_number]));  
            //     }
            // } 

            // len = strlen(param);
            // if ((len > 5) && (param[len-1] == 'p') && (param[len-2] == 'm') && (param[len-2] == 't'))
            // { 
            //     period_number = -1;
            //     sscanf(param, "ts%dtmp", &period_number);
            //     if ((period_number >= 0) && (period_number < NUM_ROWS(cfg->thermostat_period_setpoint_index)))
            //     {
            //         sscanf(value, "%d", &(cfg->thermostat_period_setpoint_index[period_number]));  
            //     }
            // }             


        }
        i++;
    }

    // check for duplicates and remove
    CLIP(app_web.thermostat_period_row, 0, NUM_ROWS(cfg->setpoint_start_mow));
    for(i=0; i<NUM_ROWS(cfg->setpoint_start_mow); i++)
    {
        if ((i != app_web.thermostat_period_row) &&
            (cfg->setpoint_start_mow[i] >= 0) &&
            (cfg->setpoint_start_mow[i] == cfg->setpoint_start_mow[app_web.thermostat_period_row]))
        {
            printf("Duplicate thermostat period deleted\n");
            cfg->setpoint_start_mow[i] = -1;
        }
    }    

    // sort the schedule into ascending order by mow
    for(i=1; i<NUM_ROWS(cfg->setpoint_start_mow); i++)
    {
        key_mow = cfg->setpoint_start_mow[i];
        key_temp = cfg->setpoint_temperaturex10[i];  
        key_heat_temp = cfg->setpoint_heating_temperaturex10[i]; 
        key_cool_temp = cfg->setpoint_cooling_temperaturex10[i];                  
        key_mode = cfg->setpoint_mode[i];

        j = i - 1;

        while ((j >= 0) && (cfg->setpoint_start_mow[j] > key_mow))
        {
            cfg->setpoint_start_mow[j+1] = cfg->setpoint_start_mow[j];
            cfg->setpoint_temperaturex10[j+1] = cfg->setpoint_temperaturex10[j]; 
            cfg->setpoint_heating_temperaturex10[j+1] = cfg->setpoint_heating_temperaturex10[j]; 
            cfg->setpoint_cooling_temperaturex10[j+1] = cfg->setpoint_cooling_temperaturex10[j];                         
            cfg->setpoint_mode[j+1] = cfg->setpoint_mode[j];            
            j = j - 1;
        }

        cfg->setpoint_start_mow[j+1] = key_mow;
        cfg->setpoint_temperaturex10[j+1] = key_temp; 
        cfg->setpoint_heating_temperaturex10[j+1] = key_heat_temp; 
        cfg->setpoint_cooling_temperaturex10[j+1] = key_cool_temp;                 
        cfg->setpoint_mode[j+1] = key_mode;             
    }

    // update the schedule grid
    make_schedule_grid();

    // write config changes to flash
    config_changed();
#endif
    // Send the next page back to the user
    return "/t_schedule.shtml";
    
}

/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_thermostat_period_delete_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
#ifdef INCORPORATE_THERMOSTAT
    int i = 0;
    char *param = NULL;
    char *value = NULL;
    int new_relay_normally_open = 0; 
    //int new_irrigation_test_enable = 0;      
    int new_gpio = 0;
    int period_number = -1;  
    int setpoint_index = -1;
    int new_zone_max = 0;
    int len = 0;
       


    printf("Got request to delete thermostat period. row = %d\n", app_web.thermostat_period_row);

    dump_parameters(iIndex, iNumParams, pcParam, pcValue);
 
    i = 0;
    while (i < iNumParams)
    {
        param = pcParam[i];
        value = pcValue[i];

        if (param && value)
        {
            printf("Parameter: %s has Value: %s\n", param, value);  

            len = strlen(param);
            if ((len >= 1) && (param[0] == 'x'))
            { 
                sscanf(value, "%d", &(app_web.thermostat_period_row));
                printf("Got request to delete thermostat period. row = %d\n", app_web.thermostat_period_row);
                CLIP(app_web.thermostat_period_row, 0, NUM_ROWS(cfg->setpoint_start_mow));  
                if ((app_web.thermostat_period_row >=0) && (app_web.thermostat_period_row < NUM_ROWS(cfg->setpoint_start_mow)))
                {
                    printf("Deleting row %d by setting mow to -1\n", app_web.thermostat_period_row);
                    cfg->setpoint_start_mow[app_web.thermostat_period_row] = -1;

                    // update the schedule grid
                    make_schedule_grid();

                    // write config changes to flash
                    config_changed();
                }                
            } 
        }
        i++;
    }
#endif
    // Send the next page back to the user
    return "/t_schedule.shtml";
    
}

// /*!
//  * \brief cgi handler
//  *
//  * \param[in]  iIndex       index of cgi handler in cgi_handlers table
//  * \param[in]  iNumParams   number of parameters
//  * \param[in]  pcParam      parameter name
//  * \param[in]  pcValue      parameter value 
//  * 
//  * \return nothing
//  */
// const char * cgi_thermostat_period_add_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
// {
//     int i = 0;
//     char *param = NULL;
//     char *value = NULL;
//     int new_relay_normally_open = 0; 
//     int new_irrigation_test_enable = 0;      
//     int new_gpio = 0;
//     int period_number = -1;  
//     int setpoint_index = -1;
//     int new_zone_max = 0;
//     int len = 0;
//     char *next_page = "/t_schedule.shtml";
       


//     printf("Got request to add thermostat period. row = %d\n", app_web.thermostat_period_row);

//     dump_parameters(iIndex, iNumParams, pcParam, pcValue);

//     for(i=0; i < NUM_ROWS(cfg->setpoint_start_mow); i++)
//     {
//         if (cfg->setpoint_start_mow[i] < 0)  // TODO: should we use the setpoint valid function? slower
//         {
//             app_web.thermostat_period_row = i;
//             cfg->setpoint_start_mow[i] = app_web.thermostat_day*24*60;
//             if (cfg->use_archaic_units)
//             {
//                 cfg->setpoint_temperaturex10[i] = SETPOINT_TEMP_DEFAULT_F;
//                 cfg->setpoint_heating_temperaturex10[i] = SETPOINT_TEMP_DEFAULT_F;
//                 cfg->setpoint_cooling_temperaturex10[i] = SETPOINT_TEMP_DEFAULT_F;                                
//             }
//             else
//             {
//                 cfg->setpoint_temperaturex10[i] = SETPOINT_TEMP_DEFAULT_C;
//                 cfg->setpoint_heating_temperaturex10[i] = SETPOINT_TEMP_DEFAULT_C;
//                 cfg->setpoint_cooling_temperaturex10[i] = SETPOINT_TEMP_DEFAULT_C;                                
//             }
//             cfg->setpoint_mode[i] = HVAC_AUTO;
//             next_page = "/tp_edit.shtml";
//             break;
//         }
//     }

//     // Send the next page back to the user
//     return(next_page);
    
// }

/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_thermostat_period_edit_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    char *param = NULL;
    char *value = NULL;
    int new_relay_normally_open = 0; 
    //int new_irrigation_test_enable = 0;      
    int new_gpio = 0;
    int period_number = -1;  
    int setpoint_index = -1;
    int new_zone_max = 0;
    int len = 0;
       


    printf("Got request to edit thermostat period. row = %d\n", app_web.thermostat_period_row);

    dump_parameters(iIndex, iNumParams, pcParam, pcValue);
 
    i = 0;
    while (i < iNumParams)
    {
        param = pcParam[i];
        value = pcValue[i];

        if (param && value)
        {
            printf("Parameter: %s has Value: %s\n", param, value);  

            len = strlen(param);
            if ((len >= 1) && (param[0] == 'x'))
            { 
                sscanf(value, "%d", &(app_web.thermostat_period_row));
                printf("Got request to edit thermostat period. row = %d\n", app_web.thermostat_period_row);
                CLIP(app_web.thermostat_period_row, 0, NUM_ROWS(cfg->setpoint_start_mow));                
            } 
        }
        i++;
    }

    // Send the next page back to the user
    return "/tp_edit.shtml";
    
}

/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_thermostat_period_cancel_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    char *param = NULL;
    char *value = NULL;
    int new_relay_normally_open = 0; 
    //int new_irrigation_test_enable = 0;      
    int new_gpio = 0;
    int period_number = -1;  
    int setpoint_index = -1;
    int new_zone_max = 0;
    int len = 0;
       


    printf("Got request to cancel editing thermostat period. row = %d\n", app_web.thermostat_period_row);

    dump_parameters(iIndex, iNumParams, pcParam, pcValue);
 
    // Send the next page back to the user
    return "/t_schedule.shtml";    
}


/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_thermostat_schedule_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    char *param = NULL;
    char *value = NULL;
    int new_relay_normally_open = 0; 
    //int new_irrigation_test_enable = 0;      
    int new_gpio = 0;
    int period_number = -1;  
    int setpoint_index = -1;
    int new_zone_max = 0;
    int len = 0;
       


    printf("Got request to display thermostat schedule. row = %d\n", app_web.thermostat_period_row);

    dump_parameters(iIndex, iNumParams, pcParam, pcValue);

    i = 0;
    while (i < iNumParams)
    {
        param = pcParam[i];
        value = pcValue[i];

        if (param && value)
        {
            printf("Parameter: %s has Value: %s\n", param, value);    

            len = strlen(param);
            if ((len >= 3) && (param[0] == 'd') && (param[1] == 'a') && (param[2] == 'y'))
            { 
                sscanf(value, "%d", &(app_web.thermostat_day));
                CLIP(app_web.thermostat_day, 0, 6);  
            } 
        }
        i++;
    }

 
    // Send the next page back to the user
    return "/t_schedule.shtml";    
}

/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_powerwall_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    char *param = NULL;
    char *value = NULL; 

    // despicable but necessary as we only receive parameter when checked
    cfg->weather_station_enable = 0;
       
    //dump_parameters(iIndex, iNumParams, pcParam, pcValue);
 
    i = 0;
    while (i < iNumParams)
    {
        param = pcParam[i];
        value = pcValue[i];

        if (param && value)
        {
            //printf("Parameter: %s has Value: %s\n", param, value);


            if (strcasecmp("pwip", param) == 0)
            {
                STRNCPY(cfg->powerwall_ip, value, sizeof(cfg->powerwall_ip));
            }

            if (strcasecmp("pwhost", param) == 0)
            {
                STRNCPY(cfg->powerwall_hostname, value, sizeof(cfg->powerwall_hostname));
            }      
            
            if (strcasecmp("pwpass", param) == 0)
            {
                if (strcasecmp(value, "********") != 0)
                {
                    STRNCPY(cfg->powerwall_password, value, sizeof(cfg->powerwall_password));
                }
            }              
            
            if (strcasecmp("pwgdhd", param) == 0)
            {
                cfg->grid_down_heating_setpoint_decrease = get_int_with_tenths_from_string(value);  
                printf("CGI setting grid down heating setpoint decrease to %d\n", cfg->grid_down_heating_setpoint_decrease);
            }

            if (strcasecmp("pwgdci", param) == 0)
            {
                cfg->grid_down_cooling_setpoint_increase = get_int_with_tenths_from_string(value);  
            }

            if (strcasecmp("pwblhd", param) == 0)
            {
                cfg->grid_down_heating_disable_battery_level = get_int_with_tenths_from_string(value);  
            }

            if (strcasecmp("pwblhe", param) == 0)
            {
                cfg->grid_down_heating_enable_battery_level = get_int_with_tenths_from_string(value);  
            } 
            
            if (strcasecmp("pwblcd", param) == 0)
            {
                cfg->grid_down_cooling_disable_battery_level = get_int_with_tenths_from_string(value);  
            }     

            if (strcasecmp("pwblce", param) == 0)
            {
                cfg->grid_down_cooling_enable_battery_level = get_int_with_tenths_from_string(value);  
            }                                       
        }

        i++;
    }

    // Send the next page back to the user
    config_changed();

    return "/powerwall.shtml";
}


/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_thermostat_copy_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
#ifdef INCORPORATE_THERMOSTAT
    int i = 0;
    char *param = NULL;
    char *value = NULL;
    int new_relay_normally_open = 0; 
    //int new_irrigation_test_enable = 0;      
    int new_gpio = 0;
    int period_number = -1;  
    int setpoint_index = -1;
    int new_zone_max = 0;
    int len = 0;
    int copy_destination;
       


    printf("Got request to copy thermostat schedule from day %sd\n", app_web.thermostat_day);

    dump_parameters(iIndex, iNumParams, pcParam, pcValue);

    i = 0;
    while (i < iNumParams)
    {
        param = pcParam[i];
        value = pcValue[i];

        if (param && value)
        {
            printf("Parameter: %s has Value: %s\n", param, value);    

            len = strlen(param);
            if ((len >= 3) && (param[0] == 'd') && (param[1] == 'a') && (param[2] == 'y'))
            { 
                sscanf(value, "%d", &(app_web.thermostat_day));
                CLIP(app_web.thermostat_day, 0, 6);  
            } 

            len = strlen(param);
            if (strcasecmp("tscpy", param) == 0)
            { 
                sscanf(value, "%d", &(copy_destination));
                CLIP(copy_destination, 0, 9);  

                printf("copy destination is %d\n", copy_destination);
                copy_schedule(app_web.thermostat_day, copy_destination);
            }             
        }
        i++;
    }

    // update the schedule grid
    make_schedule_grid();

    // write config changes to flash
    config_changed();
 
#endif
    // Send the next page back to the user
    return "/t_schedule.shtml";    
}


/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_thermostat_gpio_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    char *param = NULL;
    char *value = NULL;
    int len = 0;
    int temp = 0;
       

    dump_parameters(iIndex, iNumParams, pcParam, pcValue);

    i = 0;
    while (i < iNumParams)
    {
        param = pcParam[i];
        value = pcValue[i];

        if (param && value)
        {
            printf("Parameter: %s has Value: %s\n", param, value);    

            len = strlen(param);

            if (strcasecmp("thgpio", param) == 0)
            {
                if (!strcasestr(value, "none"))
                { 
                    sscanf(value, "%d", &temp);

                    if (gpio_valid(temp))
                    {
                        cfg->heating_gpio = temp;
                    }
                }                
            }     
            
            if (strcasecmp("tcgpio", param) == 0)
            { 
                if (!strcasestr(value, "none"))
                {                 
                    sscanf(value, "%d", &temp);

                    if (gpio_valid(temp))
                    {
                        cfg->cooling_gpio = temp;
                    } 
                }               
            }    
            
            if (strcasecmp("tfgpio", param) == 0)
            {
                if (!strcasestr(value, "none"))
                { 
                    sscanf(value, "%d", &temp);

                    if (gpio_valid(temp))
                    {
                        cfg->fan_gpio = temp;
                    }    
                }            
            }  


            if (strcasecmp("tacgpio", param) == 0)
            {
                if (!strcasestr(value, "none"))
                { 
                    sscanf(value, "%d", &temp);

                    if (gpio_valid(temp))
                    {
                        cfg->thermostat_temperature_sensor_clock_gpio = temp;
                    }    
                }            
            } 

            if (strcasecmp("tadgpio", param) == 0)
            {
                if (!strcasestr(value, "none"))
                { 
                    sscanf(value, "%d", &temp);

                    if (gpio_valid(temp))
                    {
                        cfg->thermostat_temperature_sensor_data_gpio = temp;
                    }    
                }            
            } 

            if (strcasecmp("tlcgpio", param) == 0)
            {
                if (!strcasestr(value, "none"))
                { 
                    sscanf(value, "%d", &temp);

                    if (gpio_valid(temp))
                    {
                        cfg->thermostat_seven_segment_display_clock_gpio = temp;
                    }    
                }            
            } 

            if (strcasecmp("tldgpio", param) == 0)
            {
                if (!strcasestr(value, "none"))
                { 
                    sscanf(value, "%d", &temp);

                    if (gpio_valid(temp))
                    {
                        cfg->thermostat_seven_segment_display_data_gpio = temp;
                    }    
                }            
            } 

            if (strcasecmp("tbugpio", param) == 0)
            {
                if (!strcasestr(value, "none"))
                { 
                    sscanf(value, "%d", &temp);

                    if (gpio_valid(temp))
                    {
                        cfg->thermostat_increase_button_gpio = temp;
                    }    
                }            
            } 

            if (strcasecmp("tbdgpio", param) == 0)
            {
                if (!strcasestr(value, "none"))
                { 
                    sscanf(value, "%d", &temp);

                    if (gpio_valid(temp))
                    {
                        cfg->thermostat_decrease_button_gpio = temp;
                    }    
                }            
            } 

            if (strcasecmp("tbmgpio", param) == 0)
            {
                if (!strcasestr(value, "none"))
                { 
                    sscanf(value, "%d", &temp);

                    if (gpio_valid(temp))
                    {
                        cfg->thermostat_mode_button_gpio = temp;
                    }    
                }            
            }                       
        }
        i++;
    }

    // write config changes to flash
    config_changed();
 
    // Send the next page back to the user
    return "/t_gpio.shtml";    
}



/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_temperature_sensors(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    char *param = NULL;
    char *value = NULL;
       
    //dump_parameters(iIndex, iNumParams, pcParam, pcValue);

    // set off by default
    cfg->led_strip_remote_enable  = 0; 

    i = 0;
    while (i < iNumParams)
    {
        param = pcParam[i];
        value = pcValue[i];

        if (param && value)
        {
            //printf("Parameter: %s has Value: %s\n", param, value);

            if (strcasecmp("tsadr1", param) == 0)
            {
                STRNCPY(cfg->temperature_sensor_remote_ip[0], value, sizeof(cfg->temperature_sensor_remote_ip[0]));
            }
            if (strcasecmp("tsadr2", param) == 0)
            {
                STRNCPY(cfg->temperature_sensor_remote_ip[1], value, sizeof(cfg->temperature_sensor_remote_ip[1]));
            }
            if (strcasecmp("tsadr3", param) == 0)
            {
                STRNCPY(cfg->temperature_sensor_remote_ip[2], value, sizeof(cfg->temperature_sensor_remote_ip[2]));
            }
            if (strcasecmp("tsadr4", param) == 0)
            {
                STRNCPY(cfg->temperature_sensor_remote_ip[3], value, sizeof(cfg->temperature_sensor_remote_ip[3]));
            }
            if (strcasecmp("tsadr5", param) == 0)
            {
                STRNCPY(cfg->temperature_sensor_remote_ip[4], value, sizeof(cfg->temperature_sensor_remote_ip[4]));
            }
            if (strcasecmp("tsadr6", param) == 0)
            {
                STRNCPY(cfg->temperature_sensor_remote_ip[5], value, sizeof(cfg->temperature_sensor_remote_ip[5]));
            }
        }

        i++;
    }

    // Send the next page back to the user
    config_changed();
    return "/t_sensors.shtml";
}

/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_advanced_settings(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    char *param = NULL;
    char *value = NULL;
    int setting = 0;
       
    //dump_parameters(iIndex, iNumParams, pcParam, pcValue);

    i = 0;
    while (i < iNumParams)
    {
        param = pcParam[i];
        value = pcValue[i];

        if (param && value)
        {
            //printf("Parameter: %s has Value: %s\n", param, value);

            if (strcasecmp("htclm", param) == 0)
            {
                sscanf(value, "%d", &setting);
                CLIP(setting, 1, 60);
                cfg->heating_to_cooling_lockout_mins = setting;
            }
            if (strcasecmp("mhonm", param) == 0)
            {
                sscanf(value, "%d", &setting);
                CLIP(setting, 1, 60);
                cfg->minimum_heating_on_mins = setting;
            }
            if (strcasecmp("mconm", param) == 0)
            {
                sscanf(value, "%d", &setting);
                CLIP(setting, 1, 60);
                cfg->minimum_cooling_on_mins = setting;
            }
            if (strcasecmp("mhoffm", param) == 0)
            {
                sscanf(value, "%d", &setting);
                CLIP(setting, 1, 60);
                cfg->minimum_heating_off_mins = setting;
            }
            if (strcasecmp("mcoffm", param) == 0)
            {
                sscanf(value, "%d", &setting);
                CLIP(setting, 1, 60);
                cfg->minimum_cooling_off_mins = setting;
            }
            if (strcasecmp("hvachys", param) == 0)
            {
                setting = get_int_with_tenths_from_string(value); 
                CLIP(setting, 10, 100);
                cfg->thermostat_hysteresis = setting; 
            }
            if (strcasecmp("disbri", param) == 0)
            {
                sscanf(value, "%d", &setting);
                CLIP(setting, 0, 7);
                cfg->thermostat_display_brightness = setting; 
            }  
            if (strcasecmp("disdig", param) == 0)
            {
                sscanf(value, "%d", &setting);
                CLIP(setting, 0, 6);
                cfg->thermostat_display_num_digits = setting; 
            }                       
        }

        i++;
    }

    // Send the next page back to the user
    config_changed();
    return "/t_advanced.shtml";
}

/*!
 * \brief cgi handler
 *
 * \param[in]  iIndex       index of cgi handler in cgi_handlers table
 * \param[in]  iNumParams   number of parameters
 * \param[in]  pcParam      parameter name
 * \param[in]  pcValue      parameter value 
 * 
 * \return nothing
 */
const char * cgi_anemometer_handler(int iIndex, int iNumParams, char *pcParam[], char *pcValue[], WEB_SESSION_STATE_T *connection_state)
{
    int i = 0;
    char *param = NULL;
    char *value = NULL;
       
    //dump_parameters(iIndex, iNumParams, pcParam, pcValue);

    // set off by default
    cfg->anemometer_remote_enable  = 0; 

    i = 0;
    while (i < iNumParams)
    {
        param = pcParam[i];
        value = pcValue[i];

        if (param && value)
        {
            //printf("Parameter: %s has Value: %s\n", param, value);

            if (strcasecmp("anip", param) == 0)
            {
                STRNCPY(cfg->anemometer_remote_ip, value, sizeof(cfg->anemometer_remote_ip));
            }
            
            if (strcasecmp("anen", param) == 0)
            {
                if (value[0])
                {
                    cfg->anemometer_remote_enable = 1;
                } 
                else
                {
                    cfg->anemometer_remote_enable = 0;  // this should never happen, since the parameter is only passed if "on"
                }   
            } 
        }

        i++;
    }

    // Send the next page back to the user
    config_changed();
    return "/weather.shtml";
}





static const MY_CGI_T application_cgi_handlers[] = 
{
    {"/cgi_schedule.shtml",                   cgi_schedule_handler},
    // {"/cgi_sunday.shtml",                     cgi_weekday_handler},   //-START- days of week must be consecutive AND start at index 1
    // {"/cgi_monday.shtml",                     cgi_weekday_handler},
    // {"/cgi_tuesday.shtml",                    cgi_weekday_handler},
    // {"/cgi_wednesday.shtml",                  cgi_weekday_handler},
    // {"/cgi_thursday.shtml",                   cgi_weekday_handler},
    // {"/cgi_friday.shtml",                     cgi_weekday_handler},
    // {"/cgi_saturday.shtml",                   cgi_weekday_handler},   //-END- days of week must be consecutive 
    {"/cgi_day.shtml",                        cgi_weekday_handler},    
    {"/cgi_durinc.shtml",                     cgi_inc_duration_handler}, 
    {"/cgi_durdec.shtml",                     cgi_dec_duration_handler},    
    {"/cgi_hrinc.shtml",                      cgi_inc_hour_handler}, 
    {"/cgi_mininc.shtml",                     cgi_inc_minute_handler},  
    {"/cgi_hrdec.shtml",                      cgi_dec_hour_handler}, 
    {"/cgi_mindec.shtml",                     cgi_dec_minute_handler},    
    {"/cgi_aled.shtml",                       cgi_led_handler},   
    {"/cgi_psched.shtml",                     cgi_portrait_schedule_handler},     
    {"/cgi_dsched.shtml",                     cgi_day_schedule_handler},   
    {"/cgi_mood.shtml",                       cgi_mood_handler},        
    {"/cgi_remote_led_strips.shtml",          cgi_remote_led_strips},    
    {"/cgi_relay.shtml",                      cgi_relay_handler}, 
    {"/cgi_relay_test_stop.shtml",            cgi_relay_test_stop_handler}, 
    {"/cgi_relay_test_start.shtml",           cgi_relay_test_start_handler},     
    {"/cgi_led_pattern.shtml",                cgi_led_pattern_handler},   
    {"/cgi_led_strip.shtml",                  cgi_led_strip_handler},  
    {"/cgi_anemometer.shtml",                 cgi_anemometer_handler},  
    {"/cgi_ecowitt.shtml",                    cgi_ecowitt_handler},        
};

/**
 * Global CGI handler used when LWIP_HTTPD_CGI_SSI == 1 (new style)
 * 
 * @param uri The URI requested by the client (e.g., "/cgi_leds.shtml")
 * @param iNumParams Number of parameters parsed from the query string
 * @param pcParam Array of parameter name strings
 * @param pcValue Array of parameter value strings
 * @return The filename/URI of the page to load next (e.g., "/index.shtml")
 */
void application_cgi_handler(struct fs_file *file, const char* uri, int iNumParams, 
                       char **pcParam, char **pcValue, void *connection_state) 
{
    int i;
    WEB_SESSION_STATE_T *session = NULL;

    // all html files requiring cgi have file names begining with "/cgi_"
    if (strncasecmp("/cgi_", uri, 5) == 0)
    {        
        for(i=0; i<NUM_ROWS(application_cgi_handlers); i++)
        {
            //printf("checking CGI URI: %s vs %s\n", application_cgi_handlers[i].pcCGIName, uri);
            if (strcasecmp(application_cgi_handlers[i].pcCGIName, uri) == 0) 
            {
                if (application_cgi_handlers[i].pfnCGIHandler)
                {                
                    //printf("calling handler for %s\n", application_cgi_handlers[i].pcCGIName);
                    application_cgi_handlers[i].pfnCGIHandler(i, iNumParams, pcParam, pcValue, (WEB_SESSION_STATE_T *)connection_state);
                }
                break;
            }
        }
    }
}


/**
 * Called by lwIP when an HTTP file is opened.
 * Return a pointer to your state data or NULL if not needed.
 */
void *fs_state_init(struct fs_file *file, const char *name)
{
    WEB_SESSION_STATE_T *session = NULL;

    if (strncasecmp("/cgi_", name, 5) == 0)
    {
        if (file->state == NULL)
        {
            // allocate block memory for this specific file request session
            session = (WEB_SESSION_STATE_T *)mem_malloc(sizeof(WEB_SESSION_STATE_T));
            if (session) 
            {
                // set baseline defaults
                session->redirect_url = "/index.shtml"; 

                // bind custom tracking struct directly to the file instance
                file->state = session;             
                //printf("allocated memory for web context @%p\n", session);
            }
        }
        else
        {
            printf("refusing to allocate memory for web context as it already exists\n");
        } 
    }

    return session; 
}

/**
 * Called by lwIP when an HTTP file is closed.
 * Use this to free memory allocated in fs_state_init.
 */
void fs_state_free(struct fs_file *file, void *state)
{
    if (state != NULL) 
    {
        //printf("RELEASING web context memory @%p\n", file->state);    
        mem_free(state);
        file->state = NULL;
    }    
}