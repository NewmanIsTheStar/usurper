/**
 * Copyright (c) 2024 NewmanIsTheStar
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */


#include "lwip/sockets.h"
#include "lwip/apps/httpd.h"
#include "calendar.h"
#include "utility.h"
#include "application_config.h"
#include "pluto.h"
#include "system_web.h"
#include "application_web.h"
// #include "hc_task.h"
#include "system_ssi.h"
#include "application_config.h"
#include "led_strip.h"


#ifdef USE_GIT_HASH_AS_VERSION
#include "githash.h"
#endif

extern uint32_t unix_time;
extern APP_WEB_VARIABLES_T app_web;
extern SYS_WEB_VARIABLES_T sys_web;
extern APP_CONFIG_T config;
extern char *current_calendar_web_page;



u16_t application_ssi_handler(int iIndex, char *pcInsert, int iInsertLen, void *connection_state, int *error_status)
{
    size_t printed;
    char timestamp[50];
    uint32_t us_now;
    long temp;
    long upper;
    long lower;
    int i;
    bool new_thermostat_period_found = false;
    int grid_x = 0;
    int grid_y = 0;
    bool first_item_printed = false;
    char gpio_list[192];

    switch(iIndex) 
    {
        // *** application  SSI start ***
        case SSI_redir:
            if (((WEB_SESSION_STATE_T *)connection_state)->redirect_url)
            {
                printed = snprintf(pcInsert, iInsertLen, "%s", ((WEB_SESSION_STATE_T *)connection_state)->redirect_url);
            }
            else
            {
                printed = snprintf(pcInsert, iInsertLen, "/index.shtml");
            }
            break;  
        case SSI_appsts: // appsts
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", app_web.status_message); 
        }  
        break;            
        case SSI_caldr:  
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", current_calendar_web_page);    
        }
        break; 

        case SSI_usurped:  // usurped
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", app_web.last_usurped_timestring);    
        }
        break;
        case SSI_cmplte:  // cmplte
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", app_web.last_completed_timestring);    
        }
        break;        
        // case SSI_time: // time
        // {
        //     if(!get_timestamp(timestamp, sizeof(timestamp), false, false)) {
        //         printed = snprintf(pcInsert, iInsertLen, "%s", timestamp);
        //     }
        //     else {
        //         printed = snprintf(pcInsert, iInsertLen, "Time unavailable");   
        //     }
        // }
        // break;        
        case SSI_temp: // temp
        {
            if (!sys->use_archaic_units)
            {
                printed = snprintf(pcInsert, iInsertLen, "%c%d.%d", app_web.outside_temperature<0?'-':' ', abs(app_web.outside_temperature/10), abs(app_web.outside_temperature%10)); 
            }
            else
            {
                temp = (app_web.outside_temperature*9)/5 + 320;
                printed = snprintf(pcInsert, iInsertLen, "%c%ld.%ld", temp<0?'-':' ', abs(temp)/10, abs(temp%10));
            }              
        }
        break;
        case SSI_wind: // wind
        {
            if (cfg->anemometer_remote_enable)
            {
                i = app_web.anemometer_wind_speed;
            }         
            else
            {
                i = app_web.wind_speed;
            }

            if (!sys->use_archaic_units)
            {
                printed = snprintf(pcInsert, iInsertLen, "%d.%d", i/10, i%10); 
            }
            else
            {
                temp = (i*3281 + 500)/1000;
                printed = snprintf(pcInsert, iInsertLen, "%ld.%ld", temp/10, temp%10);
            }              
        } 
        break;  
        case SSI_rain: // rain
        {
            if (!sys->use_archaic_units)
            {
                printed = snprintf(pcInsert, iInsertLen, "%d.%d", app_web.daily_rain/10, app_web.daily_rain%10); 
            }
            else
            {
                temp = (10*app_web.daily_rain + 127)/254;
                printed = snprintf(pcInsert, iInsertLen, "%ld.%ld", temp/10, temp%10);
            }            
        }  
        break;
        case SSI_lstpck: // lstpck
        {
            if (app_web.us_last_rx_packet)
            {
                us_now = time_us_32();
                printed = snprintf(pcInsert, iInsertLen, "%lu s", (us_now - app_web.us_last_rx_packet)/1000000);   
            }
            else
            {
                printed = snprintf(pcInsert, iInsertLen, "never");   
            }
        }  
        break;     
        // case SSI_dogtme: // dogtme
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", app_web.watchdog_timestring); 
        // }  
        // break;   
        case SSI_rainwk: // rainwk
        {          
            if (!sys->use_archaic_units)
            {
                printed = snprintf(pcInsert, iInsertLen, "%d.%d", app_web.weekly_rain/10, app_web.weekly_rain%10); 
            }
            else
            {
                temp = (10*app_web.weekly_rain + 127)/254;
                printed = snprintf(pcInsert, iInsertLen, "%ld.%ld", temp/10, temp%10);
            }             
        }  
        break;   
        // case SSI_status: // status
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", app_web.status_message); 
        // }  
        // break;
        case SSI_sun:    // sun
        case SSI_mon:    // mon
        case SSI_tue:    // tue
        case SSI_wed:    // wed
        case SSI_thu:    // thu
        case SSI_fri:    // fri
        case SSI_sat:    // sat
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", cfg->day_schedule_enable[iIndex-SSI_sun]?"ON":"OFF"); 
        }  
        break;
        case SSI_strt1:
        case SSI_strt2:
        case SSI_strt3:
        case SSI_strt4:
        case SSI_strt5:
        case SSI_strt6:
        case SSI_strt7:
        {
            if (cfg->day_schedule_enable[iIndex-SSI_strt1])
            {
                printed = snprintf(pcInsert, iInsertLen, "%02d : %02d", cfg->day_start[iIndex-SSI_strt1]/60, cfg->day_start[iIndex-SSI_strt1]%60);
            }
            else
            {
                if (true /*sys->personality == SPRINKLER_USURPER*/)
                {
                    printed = snprintf(pcInsert, iInsertLen, "-- : --"); 
                }
                else
                {
                    printed = snprintf(pcInsert, iInsertLen, " "); 
                }                
            }
        }
        break;
        case SSI_ctrt1:
        case SSI_ctrt2:
        case SSI_ctrt3:
        case SSI_ctrt4:
        case SSI_ctrt5:
        case SSI_ctrt6:
        case SSI_ctrt7:
        {
            if (cfg->day_schedule_enable[iIndex-SSI_ctrt1])
            {
                printed = snprintf(pcInsert, iInsertLen, "%02d : %02d", cfg->day_start[iIndex-SSI_ctrt1]/60, cfg->day_start[iIndex-SSI_ctrt1]%60);
            }
            else
            {

                printed = snprintf(pcInsert, iInsertLen, "&nbsp;");             
            }
        }
        break;        
        case SSI_dur1:
        case SSI_dur2:
        case SSI_dur3:
        case SSI_dur4:
        case SSI_dur5:
        case SSI_dur6:
        case SSI_dur7:
        {
            if (cfg->day_schedule_enable[iIndex-SSI_dur1])
            {
                printed = snprintf(pcInsert, iInsertLen, "%d", cfg->day_duration[iIndex-SSI_dur1]);    
            }
            else
            {                 
                if (true /*sys->personality == SPRINKLER_USURPER*/)
                {
                    printed = snprintf(pcInsert, iInsertLen, "--"); 
                }
                else
                {
                    printed = snprintf(pcInsert, iInsertLen, " "); 
                } 
            }
        }
        break;
        // case SSI_tz:
        // {
        //     if (cfg->timezone_offset > 0)
        //     {
        //         // leading + sign added
        //         if (cfg->timezone_offset%60 == 0)
        //         {
        //             // normal time zone with whole number of hours
        //             printed = snprintf(pcInsert, iInsertLen, "+%d", cfg->timezone_offset/60);                 
        //         }
        //         else
        //         {   // unusual time zone with hours and minutes
        //             printed = snprintf(pcInsert, iInsertLen, "+%d:%d", cfg->timezone_offset/60, abs(cfg->timezone_offset%60));    
        //         }                
        //     }
        //     else
        //     {
        //         // leading - sign automatically added
        //         if (cfg->timezone_offset%60 == 0)
        //         {
        //             // normal time zone with whole number of hours
        //             printed = snprintf(pcInsert, iInsertLen, "%d", cfg->timezone_offset/60);                 
        //         }
        //         else
        //         {   // unusual time zone with hours and minutes
        //             printed = snprintf(pcInsert, iInsertLen, "%d:%d", cfg->timezone_offset/60, abs(cfg->timezone_offset%60));    
        //         }
        //     }
        // }
        // break;
        // case SSI_dss:
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", cfg->daylightsaving_start);
        // }
        // break;
        // case SSI_dse:
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", cfg->daylightsaving_end);
        // }
        // break;   
        // case SSI_ts1:    // ts1
        // case SSI_ts2:    // ts2
        // case SSI_ts3:    // ts3
        // case SSI_ts4:    // ts4
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", cfg->time_server[iIndex-SSI_ts1]); 
        // }  
        // break; 
        // case SSI_dlse:    // dlse -- daylight saving enable
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", cfg->daylightsaving_enable?"checked":""); 
        // }  
        // break;    
        case SSI_ecoip: //ecoip
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", cfg->weather_station_ip);
        }               
        break;
        case SSI_wkrn: //wkrn
        {
            printed = snprintf(pcInsert, iInsertLen, "%d.%d", cfg->rain_week_threshold/10, cfg->rain_week_threshold%10);   
        }               
        break;        
        case SSI_dyrn: //dyrn
        {
            printed = snprintf(pcInsert, iInsertLen, "%d.%d", cfg->rain_day_threshold/10, cfg->rain_day_threshold%10);
        }               
        break; 
        case SSI_wndt: //wndt
        {
            printed = snprintf(pcInsert, iInsertLen, "%d.%d", cfg->wind_threshold/10, cfg->wind_threshold%10);
        }               
        break;
        // case SSI_ssid: //ssid
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", cfg->wifi_ssid);
        // }               
        // break;    
        // case SSI_wpass: //wpass
        // {
        //     //printed = snprintf(pcInsert, iInsertLen, "%s", cfg->wifi_password);
        //     printed = snprintf(pcInsert, iInsertLen, "********");
        // }               
        // break;    
        // case SSI_dhcp: //dhcp
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", cfg->dhcp_enable?"checked":"");
        // }               
        // break;    
        // case SSI_ipad: //ipad
        // {
        //     if (!cfg->dhcp_enable)
        //     {
        //         if (strncasecmp(cfg->ip_address, "automatic+via+DHCP", sizeof(cfg->ip_address))==0)
        //         {
        //             //cfg->ip_address[0] = 0;
        //             STRNCPY(cfg->ip_address, app_web.ip_address_string, sizeof(cfg->ip_address));   
        //         }
        //         printed = snprintf(pcInsert, iInsertLen, "%s", cfg->ip_address);
        //     }
        //     else
        //     {
        //         printed = snprintf(pcInsert, iInsertLen, "automatic via DHCP");
        //     }            
        // }               
        // break;    
        // case SSI_nmsk: //nmsk
        // {
        //     if (!cfg->dhcp_enable)
        //     {
        //         if (strncasecmp(cfg->network_mask, "automatic+via+DHCP", sizeof(cfg->network_mask))==0)
        //         {
        //             //cfg->network_mask[0] = 0;
        //             STRNCPY(cfg->network_mask, app_web.network_mask_string, sizeof(cfg->network_mask));  
        //         }                
        //         printed = snprintf(pcInsert, iInsertLen, "%s", cfg->network_mask);
        //     }
        //     else
        //     {
        //         printed = snprintf(pcInsert, iInsertLen, "automatic via DHCP");
        //     }                          
        // }               
        // break;  
        // case SSI_ltme: //ltme
        // {
        //     printed = get_local_time_string(pcInsert, iInsertLen);
        // }               
        // break;
        case SSI_rly: //rly
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", cfg->relay_normally_open?"checked":"");
        }               
        break; 
        case SSI_gpio: //gpio
        {
            if (gpio_valid(cfg->gpio_number))
            {
                printed = snprintf(pcInsert, iInsertLen, "%d", cfg->gpio_number);
            }
            else
            {
                printed = snprintf(pcInsert, iInsertLen, "-");
            }
        }               
        break;   
        case SSI_lpat: //lpat
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", get_pattern_name(cfg->led_pattern)); 
        }               
        break; 
        case SSI_lspd: //lspd
        {
            printed = snprintf(pcInsert, iInsertLen, "%d", cfg->led_speed);
        }               
        break;     
        case SSI_lpin: //lpin
        {
            if (gpio_valid(cfg->led_pin))
            {
                printed = snprintf(pcInsert, iInsertLen, "%d", cfg->led_pin);
            }
            else
            {
                printed = snprintf(pcInsert, iInsertLen, "-");
            }            
        }               
        break;                                      
        case SSI_lrgbw: //lrgbw
        {
            printed = snprintf(pcInsert, iInsertLen, "%d", cfg->led_rgbw);
        }               
        break;  
        case SSI_lnum: //lnum
        {
            printed = snprintf(pcInsert, iInsertLen, "%d", cfg->led_number);
        }               
        break;  
        // case SSI_slog: //slog
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", cfg->syslog_server_ip);
        // }
        // break;     
        case SSI_gvea: //gvea
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", cfg->govee_light_ip);
        } 
        break;   
        case SSI_wthr: //wthr
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", cfg->weather_station_ip);
        } 
        break; 
        case SSI_day1:    // day1 (sun)
        case SSI_day2:    // day2 (mon)
        case SSI_day3:    // day3 (tue)
        case SSI_day4:    // day4 (wed)
        case SSI_day5:    // day5 (thu)
        case SSI_day6:    // day6 (fri)
        case SSI_day7:    // day7 (sat)
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", cfg->day_schedule_enable[iIndex-SSI_day1]?"checked":""); 
        }  
        break;
        case SSI_gvee: //gvee
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", cfg->use_govee_to_indicate_irrigation_status?"checked":""); 
        }
        break;
        case SSI_gvei: //gvei
        {
            printed = snprintf(pcInsert, iInsertLen, "%d.%d.%d", cfg->govee_irrigation_active_red, cfg->govee_irrigation_active_green, cfg->govee_irrigation_active_blue);
        }
        break;
        case SSI_gveu: //gveu
        {
            printed = snprintf(pcInsert, iInsertLen, "%d.%d.%d", cfg->govee_irrigation_usurped_red, cfg->govee_irrigation_usurped_green, cfg->govee_irrigation_usurped_blue);
        }
        break;
        case SSI_gves: //gves
        {
            printed = snprintf(pcInsert, iInsertLen, "%d", cfg->govee_sustain_duration);
        }
        break;                        
        case SSI_lie: //lie
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", cfg->use_led_strip_to_indicate_irrigation_status?"checked":""); 
        }
        break;
        case SSI_lia: //lia
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", get_pattern_name(cfg->led_pattern_when_irrigation_active));           
        }
        break; 
        case SSI_liu: //liu
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", get_pattern_name(cfg->led_pattern_when_irrigation_terminated));            
        }
        break; 
        case SSI_lis: //lis
        {
            printed = snprintf(pcInsert, iInsertLen, "%d", cfg->led_sustain_duration);
        }
        break; 
        // case SSI_ghsh: //ghsh
        // {
        //     #ifdef USE_GIT_HASH_AS_VERSION
        //     printed = snprintf(pcInsert, iInsertLen, "%s", GITHASH);
        //     #else
        //     printed = snprintf(pcInsert, iInsertLen, "%s", PLUTO_VER);
        //     #endif
        // }                        
        // break;
        case SSI_lstsvn: //lstsvn
        {
            if (!sys->use_archaic_units)
            {
                printed = snprintf(pcInsert, iInsertLen, "%d.%d", app_web.trailing_seven_days_rain/10, app_web.trailing_seven_days_rain%10); 
            }
            else
            {
                temp = (10*app_web.trailing_seven_days_rain + 127)/254;
                printed = snprintf(pcInsert, iInsertLen, "%ld.%ld", temp/10, temp%10);
            }                
            
        }                        
        break;    
        // case SSI_dstu: //dstu
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", sys->use_archaic_units?"inches":"mm"); 
        // }                        
        // break;  
        // case SSI_spdu: //spdu
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", sys->use_archaic_units?"ft/s":"m/s"); 
        // }                        
        // break;  
        // case SSI_tmpu: //tmpu
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", sys->use_archaic_units?"F":"C"); 
        // }                        
        // break;
        // case SSI_uau: //uau
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", sys->use_archaic_units?"checked":"");
        // }               
        // break; 
        // case SSI_stck: //stck
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", app_web.stack_message);
        // }               
        // break; 
        // case SSI_ipaddr: //ipaddr
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", app_web.ip_address_string);
        // }               
        // break;   
        // case SSI_netmsk: //netmsk
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", app_web.network_mask_string);
        // }               
        // break;   
        // case SSI_gatewy: //gatewy
        // {
        //     if (!cfg->dhcp_enable)
        //     {
        //         if (strncasecmp(cfg->gateway, "automatic+via+DHCP", sizeof(cfg->gateway))==0)
        //         {
        //             //cfg->gateway[0] = 0;
        //             STRNCPY(cfg->gateway, app_web.gateway_string, sizeof(cfg->gateway));                  
        //         }                
        //         printed = snprintf(pcInsert, iInsertLen, "%s", cfg->gateway);
        //     }
        //     else
        //     {
        //         printed = snprintf(pcInsert, iInsertLen, "automatic via DHCP");
        //     }                          
        // }                   
        // break;
        // case SSI_msck: //msck
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%d", app_web.socket_max);
        // }               
        // break;  
        // case SSI_bfail: //bfail
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%d", app_web.bind_failures);
        // }               
        // break;  
        // case SSI_cfail: //cfail
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%d", app_web.connect_failures);
        // }               
        // break;  
        // case SSI_sfail: //sfail
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%d", app_web.syslog_transmit_failures);
        // }               
        // break;  
        case SSI_wfail: //wfail
        {
            printed = snprintf(pcInsert, iInsertLen, "%d", app_web.weather_station_transmit_failures);
        }               
        break;  
        case SSI_gfail: //gfail
        {
            printed = snprintf(pcInsert, iInsertLen, "%d", app_web.govee_transmit_failures);
        }               
        break;   
        // case SSI_simpe: //simpe
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", cfg->use_simplified_english?"checked":"");
        // }  
        // break;         
        // case SSI_mweek: //mweek
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", sys->use_monday_as_week_start?"checked":"");
        // }  
        // break;         
        // case SSI_colour: //colour
        // {
        //     if (cfg->use_simplified_english)
        //     {
        //         printed = snprintf(pcInsert, iInsertLen, "color");
        //     }
        //     else
        //     {
        //         printed = snprintf(pcInsert, iInsertLen, "colour");
        //     }
        // }                                                                                                                                                   
        // break; 
        case SSI_calpge: //calpge
        {
            if (sys_web.access_point_mode)
            {
                printed = snprintf(pcInsert, iInsertLen, "/network.shtml");
            }
            else
            {
                switch(sys->personality)
                {
                default:
                case NO_PERSONALITY:
                    //printf("redirecting to personality.shtml (%d)\n", sys->personality);
                    printed = snprintf(pcInsert, iInsertLen, "/personality.shtml");
                    break;
                case SPRINKLER_USURPER:
                    if (sys->use_monday_as_week_start)
                    {
                        //printf("redirecting to landscape_monday.shtml\n");
                        printed = snprintf(pcInsert, iInsertLen, "/landscape_monday.shtml");
                    }
                    else
                    {
                        //printf("redirecting to landscape.shtml\n");
                        printed = snprintf(pcInsert, iInsertLen, "/landscape.shtml");
                    }
                    break;
                case SPRINKLER_CONTROLLER:
                    if (sys->use_monday_as_week_start)
                    {
                        //printf("redirecting to landscape_monday.shtml\n");
                        printed = snprintf(pcInsert, iInsertLen, "/zm_landscape.shtml");
                    }
                    else
                    {
                        //printf("redirecting to landscape.shtml\n");
                        printed = snprintf(pcInsert, iInsertLen, "/zs_landscape.shtml");
                    }
                    break;                
                case LED_STRIP_CONTROLLER:
                    printed = snprintf(pcInsert, iInsertLen, "/led_controller.shtml");
                    break;
                case HVAC_THERMOSTAT:
                    if (sys->use_monday_as_week_start)
                    {
                        //printf("redirecting to landscape_monday.shtml\n");
                        printed = snprintf(pcInsert, iInsertLen, "/tm_thermostat.shtml");
                    }
                    else
                    {
                        //printf("redirecting to landscape.shtml\n");
                        printed = snprintf(pcInsert, iInsertLen, "/ts_thermostat.shtml");
                    }            
                    break;                
                }
            }
        }                                                                                                                                                   
        break; 
        case SSI_porpge: //porpge
        {
            if (sys_web.access_point_mode)
            {
                printed = snprintf(pcInsert, iInsertLen, "/network.shtml");
            }
            else
            {            
                switch(sys->personality)
                {
                default:
                case NO_PERSONALITY:
                    printed = snprintf(pcInsert, iInsertLen, "/personality.shtml");
                    break;
                case SPRINKLER_USURPER:
                    if (sys->use_monday_as_week_start)
                    {
                        printed = snprintf(pcInsert, iInsertLen, "/monday.shtml");
                    }
                    else
                    {
                        printed = snprintf(pcInsert, iInsertLen, "/sunday.shtml");
                    }
                    break;
                case SPRINKLER_CONTROLLER:
                    if (sys->use_monday_as_week_start)
                    {
                        printed = snprintf(pcInsert, iInsertLen, "/monday.shtml");
                    }
                    else
                    {
                        printed = snprintf(pcInsert, iInsertLen, "/sunday.shtml");
                    }
                    break;                
                case LED_STRIP_CONTROLLER:
                    printed = snprintf(pcInsert, iInsertLen, "/led_controller.shtml");
                    break;
                case HVAC_THERMOSTAT:
                    if (sys->use_monday_as_week_start)
                    {
                        printed = snprintf(pcInsert, iInsertLen, "/t_schedule.cgi?day=1");
                    }
                    else
                    {
                        printed = snprintf(pcInsert, iInsertLen, "/t_schedule.cgi?day=0");
                    }            
                    break;                
                }
            }
        }                                                                                                                                                   
        break;        
        // case SSI_swlhst: //swlhst
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", app_web.software_server);
        // }               
        // break; 
        // case SSI_swlurl: //swlurl
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", app_web.software_url);
        // }               
        // break; 
        // case SSI_swlfle: //swlfle
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", app_web.software_file);
        // }               
        // break;    
        case SSI_wse: //wse
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", cfg->weather_station_enable?"checked":"");
        }   
        break;   
        // case SSI_sloge: //sloge
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", cfg->syslog_enable?"checked":"");
        // } 
        // break;                                    
        case SSI_rsadr1: //rsdar1
        case SSI_rsadr2: //rsdar2
        case SSI_rsadr3: //rsdar3
        case SSI_rsadr4: //rsdar4
        case SSI_rsadr5: //rsdar5
        case SSI_rsadr6: //rsdar6               
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", cfg->led_strip_remote_ip[iIndex-SSI_rsadr1]); 
        }                     
        break; 
        case SSI_rse: //rse
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", cfg->led_strip_remote_enable?"checked":"");
        } 
        break;
        // case SSI_pertyp: //pertyp
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%d", sys->personality);
        // } 
        // break; 
        // case SSI_wific: //wific
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", cfg->wifi_country);
        // } 
        // break;  
        // case SSI_gway: //gway
        // {
        //     printed = snprintf(pcInsert, iInsertLen, "%s", app_web.gateway_string);
        // }                       
        // break;
        case SSI_soilm1: //soilm1
        {
            printed = snprintf(pcInsert, iInsertLen, "%d", app_web.soil_moisture[0]);
        }                       
        break;    
        case SSI_soilt1: //soilt1
        {
            printed = snprintf(pcInsert, iInsertLen, "%d", cfg->soil_moisture_threshold[0]);
        }                       
        break;   
        case SSI_z1d1d:
        case SSI_z1d2d:
        case SSI_z1d3d:
        case SSI_z1d4d:
        case SSI_z1d5d:
        case SSI_z1d6d:
        case SSI_z1d7d:
        case SSI_z2d1d:
        case SSI_z2d2d:
        case SSI_z2d3d:
        case SSI_z2d4d:
        case SSI_z2d5d:
        case SSI_z2d6d:
        case SSI_z2d7d:
        case SSI_z3d1d:
        case SSI_z3d2d:
        case SSI_z3d3d:
        case SSI_z3d4d:
        case SSI_z3d5d:
        case SSI_z3d6d:
        case SSI_z3d7d:
        case SSI_z4d1d:
        case SSI_z4d2d:
        case SSI_z4d3d:
        case SSI_z4d4d:
        case SSI_z4d5d:
        case SSI_z4d6d:
        case SSI_z4d7d:
        case SSI_z5d1d:
        case SSI_z5d2d:
        case SSI_z5d3d:
        case SSI_z5d4d:
        case SSI_z5d5d:
        case SSI_z5d6d:
        case SSI_z5d7d:
        case SSI_z6d1d:
        case SSI_z6d2d:
        case SSI_z6d3d:
        case SSI_z6d4d:
        case SSI_z6d5d:
        case SSI_z6d6d:
        case SSI_z6d7d:
        case SSI_z7d1d:
        case SSI_z7d2d:
        case SSI_z7d3d:
        case SSI_z7d4d:
        case SSI_z7d5d:
        case SSI_z7d6d:
        case SSI_z7d7d:
        case SSI_z8d1d:
        case SSI_z8d2d:
        case SSI_z8d3d:
        case SSI_z8d4d:
        case SSI_z8d5d:
        case SSI_z8d6d:
        case SSI_z8d7d:
        {  
            if (cfg->day_schedule_enable[(iIndex-SSI_z1d1d)%7])
            {
                printed = snprintf(pcInsert, iInsertLen, "%d", cfg->zone_duration[(iIndex-SSI_z1d1d)/7][(iIndex-SSI_z1d1d)%7]);
            }
            else
            {
                if (true /*sys->personality == SPRINKLER_USURPER*/)
                {
                    printed = snprintf(pcInsert, iInsertLen, "--");  
                }
                else
                {
                    printed = snprintf(pcInsert, iInsertLen, " ");  
                }
                
            }                                 
        }
        break;
        case SSI_c1d1d:
        case SSI_c1d2d:
        case SSI_c1d3d:
        case SSI_c1d4d:
        case SSI_c1d5d:
        case SSI_c1d6d:
        case SSI_c1d7d:
        case SSI_c2d1d:
        case SSI_c2d2d:
        case SSI_c2d3d:
        case SSI_c2d4d:
        case SSI_c2d5d:
        case SSI_c2d6d:
        case SSI_c2d7d:
        case SSI_c3d1d:
        case SSI_c3d2d:
        case SSI_c3d3d:
        case SSI_c3d4d:
        case SSI_c3d5d:
        case SSI_c3d6d:
        case SSI_c3d7d:
        case SSI_c4d1d:
        case SSI_c4d2d:
        case SSI_c4d3d:
        case SSI_c4d4d:
        case SSI_c4d5d:
        case SSI_c4d6d:
        case SSI_c4d7d:
        case SSI_c5d1d:
        case SSI_c5d2d:
        case SSI_c5d3d:
        case SSI_c5d4d:
        case SSI_c5d5d:
        case SSI_c5d6d:
        case SSI_c5d7d:
        case SSI_c6d1d:
        case SSI_c6d2d:
        case SSI_c6d3d:
        case SSI_c6d4d:
        case SSI_c6d5d:
        case SSI_c6d6d:
        case SSI_c6d7d:
        case SSI_c7d1d:
        case SSI_c7d2d:
        case SSI_c7d3d:
        case SSI_c7d4d:
        case SSI_c7d5d:
        case SSI_c7d6d:
        case SSI_c7d7d:
        case SSI_c8d1d:
        case SSI_c8d2d:
        case SSI_c8d3d:
        case SSI_c8d4d:
        case SSI_c8d5d:
        case SSI_c8d6d:
        case SSI_c8d7d:
        {  
            if (cfg->day_schedule_enable[(iIndex-SSI_c1d1d)%7])
            {
                printed = snprintf(pcInsert, iInsertLen, "%d min", cfg->zone_duration[(iIndex-SSI_c1d1d)/7][(iIndex-SSI_c1d1d)%7]);
            }
            else
            {
                printed = snprintf(pcInsert, iInsertLen, "&nbsp;");    
            }                                 
        }
        break;        
        case SSI_clpat: //clpat
        {
            printed = snprintf(pcInsert, iInsertLen, "%d", app_web.led_current_pattern);
        } 
        break;
        case SSI_cltran: //cltran
        {
            printed = snprintf(pcInsert, iInsertLen, "%d", app_web.led_current_transition_delay);
        } 
        break;  
        case SSI_clreq: //clreq
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", app_web.led_last_request_ip);
        } 
        break;         
        case SSI_z1gpio:
        case SSI_z2gpio:
        case SSI_z3gpio:
        case SSI_z4gpio:
        case SSI_z5gpio:
        case SSI_z6gpio:
        case SSI_z7gpio:
        case SSI_z8gpio:
        { 
            if (gpio_valid(cfg->zone_gpio[(iIndex-SSI_z1gpio)]))
            {    
                printed = snprintf(pcInsert, iInsertLen, "%d", cfg->zone_gpio[(iIndex-SSI_z1gpio)%8]);
            }
            else
            {
                printed = snprintf(pcInsert, iInsertLen, "-");
            }
        }
        break;
        case SSI_z1viz:
        case SSI_z2viz:
        case SSI_z3viz:
        case SSI_z4viz:
        case SSI_z5viz:
        case SSI_z6viz:
        case SSI_z7viz:
        case SSI_z8viz:
        {
            if ((iIndex-SSI_z1viz)%8 >= cfg->zone_max)
            {     
                printed = snprintf(pcInsert, iInsertLen, "style=\"display:none;\"");
            }
            else
            {
                printed = 0;
            }             
        }
        break; 
        case SSI_zmax: //zmax
        {
            printed = snprintf(pcInsert, iInsertLen, "%d", cfg->zone_max);
        }   
        break;     
        case SSI_rpage: //rpage
        {
            switch(sys->personality)
            {
            default:
            case NO_PERSONALITY:
            case SPRINKLER_USURPER:   
            case LED_STRIP_CONTROLLER:         
                printed = snprintf(pcInsert, iInsertLen, "/relay.shtml");
                break;
            case SPRINKLER_CONTROLLER:
                printed = snprintf(pcInsert, iInsertLen, "/z_relay.shtml");
                break;
            case HVAC_THERMOSTAT:
                printed = snprintf(pcInsert, iInsertLen, "/t_gpio.shtml");
                break;                
            }            
            
        }   
        break;                  
        case SSI_z1bviz:
        case SSI_z2bviz:
        case SSI_z3bviz:
        case SSI_z4bviz:
        case SSI_z5bviz:
        case SSI_z6bviz:
        case SSI_z7bviz:
        case SSI_z8bviz:
        {
            if ((iIndex-SSI_z1bviz)%8 >= cfg->zone_max)
            {     
                printed = snprintf(pcInsert, iInsertLen, "style=\"display:none;\"");
            }
            else
            {
                //printed = snprintf(pcInsert, iInsertLen, "style=\"width:14.285714286%%\"");
                printed = snprintf(pcInsert, iInsertLen, "style=\"width:13%%\"");                
            }             
        }
        break; 
        case SSI_z1iviz:
        case SSI_z2iviz:
        case SSI_z3iviz:
        case SSI_z4iviz:
        case SSI_z5iviz:
        case SSI_z6iviz:
        case SSI_z7iviz:
        case SSI_z8iviz:
        {
            if ((iIndex-SSI_z1iviz)%8 >= cfg->zone_max)
            {     
                printed = snprintf(pcInsert, iInsertLen, "style=\"display:none;\"");
            }
            else
            {
                printed = snprintf(pcInsert, iInsertLen, "style=\"font-size: 28px;\"");
            }             
        }
        break;   
        case SSI_z1zviz:
        case SSI_z2zviz:
        case SSI_z3zviz:
        case SSI_z4zviz:
        case SSI_z5zviz:
        case SSI_z6zviz:
        case SSI_z7zviz:
        case SSI_z8zviz:
        {
            if ((iIndex-SSI_z1zviz)%8 >= cfg->zone_max)
            {     
                printed = snprintf(pcInsert, iInsertLen, "style=\"display:none;\"");
            }
            else
            {
                //printed = snprintf(pcInsert, iInsertLen, "style=\"width:14.285714286%%\"");
                printed = snprintf(pcInsert, iInsertLen, "style=\"width:2%%\"");                
            }             
        } 
        break;      
        case SSI_z1dur:
        {
            if (sys->personality == SPRINKLER_USURPER)
            {
                printed = snprintf(pcInsert, iInsertLen, "Duration");
            }
            else
            {
                printed = snprintf(pcInsert, iInsertLen, "Zone 1 Duration");
            }
        }
        break;
        // case SSI_pernme: //pernme
        // {
        //     switch(sys->personality)
        //     {
        //     case SPRINKLER_USURPER:
        //         printed = snprintf(pcInsert, iInsertLen, "Sprinkler Usurper");
        //         break;
        //     case SPRINKLER_CONTROLLER:
        //         printed = snprintf(pcInsert, iInsertLen, "Sprinkler Controller");
        //         break;
        //     case LED_STRIP_CONTROLLER:
        //         printed = snprintf(pcInsert, iInsertLen, "LED Controller");
        //         break;
        //     case HVAC_THERMOSTAT:
        //         printed = snprintf(pcInsert, iInsertLen, "HVAC Thermostat");
        //         break;     
        //     case HOME_CONTROLLER:
        //         printed = snprintf(pcInsert, iInsertLen, "Home Controller");
        //         break;                                             
        //     default:
        //     case NO_PERSONALITY:
        //         printed = snprintf(pcInsert, iInsertLen, "No personality");
        //         break;
        //     }
        // }             
        // break;
        case SSI_irgnow: //irgnow
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", app_web.irrigation_override_enable?"checked":"");
        }   
        break;
        case SSI_sp1viz:
        case SSI_sp2viz:
        case SSI_sp3viz:
        case SSI_sp4viz:
        case SSI_sp5viz:
        case SSI_sp6viz:
        case SSI_sp7viz:
        case SSI_sp8viz:
        case SSI_sp9viz:
        case SSI_sp10viz:
        case SSI_sp11viz:
        case SSI_sp12viz:
        {
            if ((iIndex-SSI_sp1viz)%12 >= cfg->setpoint_number)
            {     
                printed = snprintf(pcInsert, iInsertLen, "style=\"display:none;\"");
            }
            else
            {
                printed = 0;
            }             
        }
        break;         
        case SSI_sp1nme: //sp1nme
        case SSI_sp2nme: //sp2nme
        case SSI_sp3nme: //sp3nme
        case SSI_sp4nme: //sp4nme
        case SSI_sp5nme: //sp5nme
        case SSI_sp6nme: //sp6nme
        case SSI_sp7nme: //sp7nme
        case SSI_sp8nme: //sp8nme
        case SSI_sp9nme: //sp9nme
        case SSI_sp10nme: //sp10nme
        case SSI_sp11nme: //sp11nme
        case SSI_sp12nme: //sp12nme
        case SSI_sp13nme: //sp13nme
        case SSI_sp14nme: //sp14nme
        case SSI_sp15nme: //sp15nme
        case SSI_sp16nme: //sp16nme
        {
            //printed = snprintf(pcInsert, iInsertLen, "%s", cfg->setpoint_name[iIndex-SSI_sp1nme]); 
            printf("error - setpoint_name is not longer supported\n");
        }                     
        break; 
        // case SSI_sp1tmp: //sp1tmp
        // case SSI_sp2tmp: //sp2tmp
        // case SSI_sp3tmp: //sp3tmp
        // case SSI_sp4tmp: //sp4tmp
        // case SSI_sp5tmp: //sp5tmp
        // case SSI_sp6tmp: //sp6tmp
        // case SSI_sp7tmp: //sp7tmp
        // case SSI_sp8tmp: //sp8tmp
        // case SSI_sp9tmp: //sp9tmp
        // case SSI_sp10tmp: //sp10tmp
        // case SSI_sp11tmp: //sp11tmp
        // case SSI_sp12tmp: //sp12tmp
        // case SSI_sp13tmp: //sp13tmp
        // case SSI_sp14tmp: //sp14tmp
        // case SSI_sp15tmp: //sp15tmp
        // case SSI_sp16tmp: //sp16tmp
        // case SSI_sp17tmp:
        // case SSI_sp18tmp:
        // case SSI_sp19tmp:
        // case SSI_sp20tmp:
        // case SSI_sp21tmp:
        // case SSI_sp22tmp:
        // case SSI_sp23tmp:
        // case SSI_sp24tmp:
        // case SSI_sp25tmp:
        // case SSI_sp26tmp:
        // case SSI_sp27tmp:
        // case SSI_sp28tmp:
        // case SSI_sp29tmp:
        // case SSI_sp30tmp:
        // case SSI_sp31tmp:
        // case SSI_sp32tmp:                
        // {
        //     switch(cfg->setpoint_mode[iIndex-SSI_sp1tmp])
        //     {
        //     case HVAC_AUTO:
        //     case HVAC_HEATING_ONLY:
        //     case HVAC_COOLING_ONLY:
        //         switch(cfg->setpoint_temperaturex10[iIndex-SSI_sp1tmp])
        //         {
        //         case SETPOINT_TEMP_INVALID_FAN:
        //         case SETPOINT_TEMP_INVALID_OFF:
        //         case SETPOINT_TEMP_UNDEFINED:
        //             printed = snprintf(pcInsert, iInsertLen, "");
        //             break;
        //         default:
        //             printed = snprintf(pcInsert, iInsertLen, "%d &deg;%c", cfg->setpoint_temperaturex10[iIndex-SSI_sp1tmp]/10, sys->use_archaic_units?'F':'C'); 

        //             // if (strlen(pcInsert) < 2)
        //             // {
        //             //     // add leading space to maintain column alignment  -- sensible indoor temperatures are 2 digits!
        //             //     printed = snprintf(pcInsert, iInsertLen, "&nbsp;&nbsp;%d", cfg->setpoint_temperaturex10[iIndex-SSI_sp1tmp]/10);    
        //             // }
        //             break;                                    
        //         }
        //         break;
        //     case HVAC_FAN_ONLY:
        //         printed = snprintf(pcInsert, iInsertLen, "-");
        //         break;                
        //     case HVAC_HEAT_AND_COOL:
        //         printed = snprintf(pcInsert, iInsertLen, "%d / %d &deg;%c", cfg->setpoint_heating_temperaturex10[iIndex-SSI_sp1tmp]/10, cfg->setpoint_cooling_temperaturex10[iIndex-SSI_sp1tmp]/10, sys->use_archaic_units?'F':'C'); 
        //         break;
        //     default:
        //     case HVAC_OFF:
        //         printed = snprintf(pcInsert, iInsertLen, "-");            
        //         break;                
        //     }
        // }                     
        // break;
        case SSI_ts1st:
        case SSI_ts2st:
        case SSI_ts3st:
        case SSI_ts4st:
        case SSI_ts5st:
        case SSI_ts6st:
        case SSI_ts7st:
        case SSI_ts8st:
        case SSI_ts9st:
        case SSI_ts10st:
        case SSI_ts11st:
        case SSI_ts12st:
        case SSI_ts13st:
        case SSI_ts14st:
        case SSI_ts15st:
        case SSI_ts16st:
        case SSI_ts17st:
        case SSI_ts18st:
        case SSI_ts19st:
        case SSI_ts20st:
        case SSI_ts21st:
        case SSI_ts22st:
        case SSI_ts23st:
        case SSI_ts24st:
        case SSI_ts25st:
        case SSI_ts26st:
        case SSI_ts27st:
        case SSI_ts28st:
        case SSI_ts29st:
        case SSI_ts30st:
        case SSI_ts31st:
        case SSI_ts32st:                        
        {
            //printed = mow_to_string(pcInsert, iInsertLen, cfg->setpoint_start_mow[iIndex-SSI_ts1st]);
            printed = mow_to_time_string(pcInsert, iInsertLen, cfg->setpoint_start_mow[iIndex-SSI_ts1st]);            
        }
        break; 
        // case SSI_sp1mde:
        // case SSI_sp2mde:
        // case SSI_sp3mde:
        // case SSI_sp4mde:
        // case SSI_sp5mde:
        // case SSI_sp6mde:
        // case SSI_sp7mde:
        // case SSI_sp8mde:
        // case SSI_sp9mde:
        // case SSI_sp10mde:
        // case SSI_sp11mde:
        // case SSI_sp12mde:
        // case SSI_sp13mde:
        // case SSI_sp14mde:
        // case SSI_sp15mde:
        // case SSI_sp16mde:
        // case SSI_sp17mde:
        // case SSI_sp18mde:
        // case SSI_sp19mde:
        // case SSI_sp20mde:
        // case SSI_sp21mde:
        // case SSI_sp22mde:
        // case SSI_sp23mde:
        // case SSI_sp24mde:
        // case SSI_sp25mde:
        // case SSI_sp26mde:
        // case SSI_sp27mde:
        // case SSI_sp28mde:
        // case SSI_sp29mde:
        // case SSI_sp30mde:
        // case SSI_sp31mde:
        // case SSI_sp32mde:                        
        // {
        //     switch(cfg->setpoint_mode[iIndex-SSI_sp1mde])
        //     {
        //     case HVAC_AUTO:
        //         printed = snprintf(pcInsert, iInsertLen, "Auto");
        //         break;
        //     case HVAC_HEATING_ONLY:
        //         printed = snprintf(pcInsert, iInsertLen, "Heat Only");
        //         break;
        //     case HVAC_COOLING_ONLY:
        //         printed = snprintf(pcInsert, iInsertLen, "Cool Only");
        //         break;                                            
        //     case HVAC_FAN_ONLY:
        //         printed = snprintf(pcInsert, iInsertLen, "Fan Only");
        //         break;
        //     case HVAC_HEAT_AND_COOL:
        //         printed = snprintf(pcInsert, iInsertLen, "Heat & Cool");
        //         break;                
        //     default:
        //         printed = snprintf(pcInsert, iInsertLen, "Default (%d)", cfg->setpoint_mode[iIndex-SSI_sp1mde]);            
        //         break;              
        //     case HVAC_OFF:
        //         printed = snprintf(pcInsert, iInsertLen, "Off");            
        //         break;   
        //     }
         
        // }
        // break;         
        case SSI_ts1en:
        case SSI_ts2en:
        case SSI_ts3en:
        case SSI_ts4en:
        case SSI_ts5en:
        case SSI_ts6en:
        case SSI_ts7en:
        case SSI_ts8en:
        case SSI_ts9en:
        case SSI_ts10en:
        case SSI_ts11en:
        case SSI_ts12en:
        case SSI_ts13en:
        case SSI_ts14en:
        case SSI_ts15en:
        case SSI_ts16en:
        {
            //printed = snprintf(pcInsert, iInsertLen, "%d", cfg->thermostat_period_end_mow[iIndex-SSI_ts1en]); 
            //printed = mow_to_string(pcInsert, iInsertLen, cfg->thermostat_period_end_mow[iIndex-SSI_ts1en]);
            printf("error - thermostat_period_end_mow is no longer supported\n");
        }
        break;                  
        case SSI_ts1vz:
        case SSI_ts2vz:
        case SSI_ts3vz:
        case SSI_ts4vz:
        case SSI_ts5vz:
        case SSI_ts6vz:
        case SSI_ts7vz:
        case SSI_ts8vz:
        case SSI_ts9vz:
        case SSI_ts10vz:
        case SSI_ts11vz:
        case SSI_ts12vz:
        case SSI_ts13vz:
        case SSI_ts14vz:
        case SSI_ts15vz:
        case SSI_ts16vz:
        case SSI_ts17vz:
        case SSI_ts18vz:
        case SSI_ts19vz:
        case SSI_ts20vz:
        case SSI_ts21vz:
        case SSI_ts22vz:
        case SSI_ts23vz:
        case SSI_ts24vz:
        case SSI_ts25vz:
        case SSI_ts26vz:
        case SSI_ts27vz:
        case SSI_ts28vz:
        case SSI_ts29vz:
        case SSI_ts30vz:
        case SSI_ts31vz:
        case SSI_ts32vz:                        
        {
            //printf("row = %d app_web.day= %d mow = %d dfm = %d\n", (iIndex-SSI_ts1vz)%16, app_web.thermostat_day, cfg->setpoint_start_mow[iIndex-SSI_ts1vz], get_day_from_mow(cfg->setpoint_start_mow[iIndex-SSI_ts1vz]));
            //if ((iIndex-SSI_ts1vz)%16 >= cfg->thermostat_period_number)
            if ((get_day_from_mow(cfg->setpoint_start_mow[iIndex-SSI_ts1vz]) != app_web.thermostat_day) ||
                (cfg->setpoint_start_mow[iIndex-SSI_ts1vz] <0))
            {     
                printed = snprintf(pcInsert, iInsertLen, "style=\"display:none;\"");
            }
            else
            {
                printed = 0;
            }             
        }
        break;   
        case SSI_ts1in:
        case SSI_ts2in:
        case SSI_ts3in:
        case SSI_ts4in:
        case SSI_ts5in:
        case SSI_ts6in:
        case SSI_ts7in:
        case SSI_ts8in:
        case SSI_ts9in:
        case SSI_ts10in:
        case SSI_ts11in:
        case SSI_ts12in:
        case SSI_ts13in:
        case SSI_ts14in:
        case SSI_ts15in:
        case SSI_ts16in:
        {
            //TODO RANGE CHECKING!!!
            //printed = snprintf(pcInsert, iInsertLen, "%s", cfg->setpoint_name[cfg->thermostat_period_setpoint_index[iIndex-SSI_ts1in]]); 
            printf("error - thermostat_period_setpoint_index is no longer supported\n");
        }
        break;                      
        case SSI_pwip:
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", cfg->powerwall_ip);
        }
        break;
        case SSI_pwhost:
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", cfg->powerwall_hostname);
        }
        break; 
        case SSI_pwpass:
        {
            //printed = snprintf(pcInsert, iInsertLen, "%s", cfg->powerwall_password);
            printed = snprintf(pcInsert, iInsertLen, "********");
        }
        break;
        case SSI_pwgdhd:
        {
            printed = snprintf(pcInsert, iInsertLen, "%ld.%ld", cfg->grid_down_heating_setpoint_decrease/10, cfg->grid_down_heating_setpoint_decrease%10);
        }
        break;        
        case SSI_pwgdci:
        {
            printed = snprintf(pcInsert, iInsertLen, "%ld.%ld", cfg->grid_down_cooling_setpoint_increase/10, cfg->grid_down_cooling_setpoint_increase%10);            
        }
        break;
        case SSI_pwblhd:
        {
            printed = snprintf(pcInsert, iInsertLen, "%ld.%ld", cfg->grid_down_heating_disable_battery_level/10, cfg->grid_down_heating_disable_battery_level%10);            
        }
        break;        
        case SSI_pwblhe:
        {
            printed = snprintf(pcInsert, iInsertLen, "%ld.%ld", cfg->grid_down_heating_enable_battery_level/10, cfg->grid_down_heating_enable_battery_level%10);            
        }
        break;
        case SSI_pwblcd:
        {
            printed = snprintf(pcInsert, iInsertLen, "%ld.%ld", cfg->grid_down_cooling_disable_battery_level/10, cfg->grid_down_cooling_disable_battery_level%10);            
        }
        break;   
        case SSI_pwblce:
        {
            printed = snprintf(pcInsert, iInsertLen, "%ld.%ld", cfg->grid_down_cooling_enable_battery_level/10, cfg->grid_down_cooling_enable_battery_level%10);            
        }
        break; 
        case SSI_tday:
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", day_name(app_web.thermostat_day));            
        }
        break;   
        case SSI_tpst:
        {
            CLIP(app_web.thermostat_period_row, 0, NUM_ROWS(cfg->setpoint_start_mow));
            //printed = mow_to_string(pcInsert, iInsertLen, cfg->setpoint_start_mow[app_web.thermostat_period_row]);
            printed = mow_to_time_string(pcInsert, iInsertLen, cfg->setpoint_start_mow[app_web.thermostat_period_row]);            
        }
        break; 
        // case SSI_tptmp:
        // {
        //     CLIP(app_web.thermostat_period_row, 0, NUM_ROWS(cfg->setpoint_temperaturex10));

        //     if (cfg->setpoint_temperaturex10[app_web.thermostat_period_row] > SETPOINT_TEMP_UNDEFINED)
        //     {
        //         printed = snprintf(pcInsert, iInsertLen, "%d", cfg->setpoint_temperaturex10[app_web.thermostat_period_row]/10); 
        //     }
        //     else
        //     {
        //         printed = snprintf(pcInsert, iInsertLen, "");
        //     }
        // }
        // break;  
        // case SSI_tphtmp:
        // {
        //     CLIP(app_web.thermostat_period_row, 0, NUM_ROWS(cfg->setpoint_heating_temperaturex10));

        //     if (cfg->setpoint_heating_temperaturex10[app_web.thermostat_period_row] > SETPOINT_TEMP_UNDEFINED)
        //     {
        //         printed = snprintf(pcInsert, iInsertLen, "%d", cfg->setpoint_heating_temperaturex10[app_web.thermostat_period_row]/10); 
        //     }
        //     else
        //     {
        //         printed = snprintf(pcInsert, iInsertLen, "");
        //     }
        // }
        // break;  
        // case SSI_tpctmp:
        // {
        //     CLIP(app_web.thermostat_period_row, 0, NUM_ROWS(cfg->setpoint_cooling_temperaturex10));

        //     if (cfg->setpoint_cooling_temperaturex10[app_web.thermostat_period_row] > SETPOINT_TEMP_UNDEFINED)
        //     {
        //         printed = snprintf(pcInsert, iInsertLen, "%d", cfg->setpoint_cooling_temperaturex10[app_web.thermostat_period_row]/10); 
        //     }
        //     else
        //     {
        //         printed = snprintf(pcInsert, iInsertLen, "");
        //     }
        // }
        // break;          
        case SSI_tpsm1:
        case SSI_tpsm2:
        case SSI_tpsm3:
        case SSI_tpsm4:
        case SSI_tpsm5:
        case SSI_tpsm6:        
        {
            CLIP(app_web.thermostat_period_row, 0, NUM_ROWS(cfg->setpoint_mode));

            if (cfg->setpoint_mode[app_web.thermostat_period_row] == (iIndex-SSI_tpsm1))
            {
                printed = snprintf(pcInsert, iInsertLen, "selected"); 
            }
            else
            {
                printed = snprintf(pcInsert, iInsertLen, ""); 
            }
        }
        break;         
        case SSI_tsaddvz:
        {
            for(i=0; i < NUM_ROWS(cfg->setpoint_start_mow); i++)
            {
                if (cfg->setpoint_start_mow[i] < 0)
                {
                    new_thermostat_period_found = true;
                    break;
                }
            }
            if (!new_thermostat_period_found)
            {     
                printed = snprintf(pcInsert, iInsertLen, "style=\"display:none;\"");
            }
            else
            {
                printed = 0;
            }            
        }
        break;
        // case SSI_tg0_0:
        // case SSI_tg0_1:
        // case SSI_tg0_2:
        // case SSI_tg0_3:
        // case SSI_tg0_4:
        // case SSI_tg0_5:
        // case SSI_tg0_6:
        // case SSI_tg0_7:
        // case SSI_tg1_0:
        // case SSI_tg1_1:
        // case SSI_tg1_2:
        // case SSI_tg1_3:
        // case SSI_tg1_4:
        // case SSI_tg1_5:
        // case SSI_tg1_6:
        // case SSI_tg1_7:
        // case SSI_tg2_0:
        // case SSI_tg2_1:
        // case SSI_tg2_2:
        // case SSI_tg2_3:
        // case SSI_tg2_4:
        // case SSI_tg2_5:
        // case SSI_tg2_6:
        // case SSI_tg2_7:
        // case SSI_tg3_0:
        // case SSI_tg3_1:
        // case SSI_tg3_2:
        // case SSI_tg3_3:
        // case SSI_tg3_4:
        // case SSI_tg3_5:
        // case SSI_tg3_6:
        // case SSI_tg3_7:
        // case SSI_tg4_0:
        // case SSI_tg4_1:
        // case SSI_tg4_2:
        // case SSI_tg4_3:
        // case SSI_tg4_4:
        // case SSI_tg4_5:
        // case SSI_tg4_6:
        // case SSI_tg4_7:
        // case SSI_tg5_0:
        // case SSI_tg5_1:
        // case SSI_tg5_2:
        // case SSI_tg5_3:
        // case SSI_tg5_4:
        // case SSI_tg5_5:
        // case SSI_tg5_6:
        // case SSI_tg5_7:
        // case SSI_tg6_0:
        // case SSI_tg6_1:
        // case SSI_tg6_2:
        // case SSI_tg6_3:
        // case SSI_tg6_4:
        // case SSI_tg6_5:
        // case SSI_tg6_6:
        // case SSI_tg6_7:
        // case SSI_tg7_0:
        // case SSI_tg7_1:
        // case SSI_tg7_2:
        // case SSI_tg7_3:
        // case SSI_tg7_4:
        // case SSI_tg7_5:
        // case SSI_tg7_6:
        // case SSI_tg7_7:
        // {
        //     grid_x = (iIndex-SSI_tg0_0)%8;  //TODO: compute array length
        //     grid_y = (iIndex-SSI_tg0_0)/8;

        //     CLIP(grid_x, 0, 7);
        //     CLIP(grid_y, 0, 7);

        //     switch(grid_x)
        //     {
        //     case 0:
        //         printed = mow_to_time_string(pcInsert, iInsertLen, app_web.thermostat_grid[grid_x][grid_y]);
        //         break;
        //     default:
        //         if (app_web.thermostat_grid[grid_x][grid_y] > SETPOINT_TEMP_UNDEFINED)
        //         {
        //             printed = snprintf(pcInsert, iInsertLen, "%d&deg;", (app_web.thermostat_grid[grid_x][grid_y]+5)/10); 
        //         }
        //         else if (app_web.thermostat_grid[grid_x][grid_y] == SETPOINT_TEMP_INVALID_OFF)
        //         {
        //             printed = snprintf(pcInsert, iInsertLen, "OFF");
        //         }
        //         else if (app_web.thermostat_grid[grid_x][grid_y] == SETPOINT_TEMP_INVALID_FAN)
        //         {
        //             printed = snprintf(pcInsert, iInsertLen, "FAN");
        //         }                
        //         else
        //         {
        //             printed = snprintf(pcInsert, iInsertLen, "&nbsp;"); 
        //         }
        //         break;
        //     }
        // }                     
        // break; 
        case SSI_tct:  // thermostat current temperature
        {
            printed = snprintf(pcInsert, iInsertLen, "%c%d.%d", app_web.thermostat_temperature<0?'-':' ', abs(app_web.thermostat_temperature/10), abs(app_web.thermostat_temperature%10)); 
            // if (!sys->use_archaic_units)
            // {
            //     printed = snprintf(pcInsert, iInsertLen, "%c%d.%d", app_web.thermostat_temperature<0?'-':' ', abs(app_web.thermostat_temperature/10), abs(app_web.thermostat_temperature%10)); 
            // }
            // else
            // {
            //     temp = (app_web.thermostat_temperature*9)/5 + 320;
            //     printed = snprintf(pcInsert, iInsertLen, "%c%ld.%ld", temp<0?'-':' ', abs(temp)/10, abs(temp%10));
            // }  
        }       
        break;  
#ifdef INCORPORATE_THERMOSTAT              
        case SSI_tcs:  // thermostat current setpoint
        {
            //temp = update_current_setpoints();
            temp = app_web.thermostat_set_point;

            printed = snprintf(pcInsert, iInsertLen, "%c%ld.%ld", temp<0?'-':' ', abs(temp)/10, abs(temp%10));                           
        }
        break;
#endif
        case SSI_thgpio:
        {
            if (gpio_valid(cfg->heating_gpio))
            {
                printed = snprintf(pcInsert, iInsertLen, "%d", cfg->heating_gpio);
            }
            else
            {
                printed = snprintf(pcInsert, iInsertLen, "none");
            }
        }
        break;
        case SSI_tcgpio:
        {
            if (gpio_valid(cfg->cooling_gpio))
            {
                printed = snprintf(pcInsert, iInsertLen, "%d", cfg->cooling_gpio);
            }
            else
            {
                printed = snprintf(pcInsert, iInsertLen, "none");
            }            
        }
        break; 
        case SSI_tfgpio:
        {
            if (gpio_valid(cfg->fan_gpio))
            {
                printed = snprintf(pcInsert, iInsertLen, "%d", cfg->fan_gpio);
            }
            else
            {
                printed = snprintf(pcInsert, iInsertLen, "none");
            }            
        }
        break;                  
        // case SSI_gpiou:
        // {
        //     print_gpio_pins_matching_default(gpio_list, sizeof(gpio_list), GP_UNINITIALIZED);
        //     printed = snprintf(pcInsert, iInsertLen, "%s", gpio_list);
        // }
        // break;  
        // case SSI_gpioif:
        // {

        //     print_gpio_pins_matching_default(gpio_list, sizeof(gpio_list), GP_INPUT_FLOATING);
        //     printed = snprintf(pcInsert, iInsertLen, "%s", gpio_list);
        
        // }
        // break; 
        // case SSI_gpioih:
        // {
               
        //     print_gpio_pins_matching_default(gpio_list, sizeof(gpio_list), GP_INPUT_PULLED_HIGH);
        //     printed = snprintf(pcInsert, iInsertLen, "%s", gpio_list);

        // }
        // break;   
        // case SSI_gpioil:
        // {            
        //     print_gpio_pins_matching_default(gpio_list, sizeof(gpio_list), GP_INPUT_PULLED_LOW);
        //     printed = snprintf(pcInsert, iInsertLen, "%s", gpio_list);        
        // }
        // break;          
        // case SSI_gpiooh:
        // {               
        //     print_gpio_pins_matching_default(gpio_list, sizeof(gpio_list), GP_OUTPUT_HIGH);
        //     printed = snprintf(pcInsert, iInsertLen, "%s", gpio_list);        
        // }
        // break; 
        // case SSI_gpiool:
        // {              
        //     print_gpio_pins_matching_default(gpio_list, sizeof(gpio_list), GP_OUTPUT_LOW);
        //     printed = snprintf(pcInsert, iInsertLen, "%s", gpio_list);       
        // }
        // break;
        case SSI_tsadr1: //tsdar1
        case SSI_tsadr2: //tsdar2
        case SSI_tsadr3: //tsdar3
        case SSI_tsadr4: //tsdar4
        case SSI_tsadr5: //tsdar5
        case SSI_tsadr6: //tsdar6               
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", cfg->temperature_sensor_remote_ip[iIndex-SSI_tsadr1]); 
        }                     
        break;      
        case SSI_tempth: //SSI_tempth
        {
            printed = snprintf(pcInsert, iInsertLen, "%d.%d", cfg->outside_temperature_threshold/10, cfg->outside_temperature_threshold%10);   
        }               
        break;          
#ifdef INCORPORATE_THERMOSTAT  
        case SSI_tint:  // thermostat indoor temperature
        {
            lower = app_web.thermostat_temperature;
            upper = app_web.thermostat_heating_set_point + cfg->thermostat_hysteresis;

            printed = snprintf(pcInsert, iInsertLen, "%c%ld.%ld", lower<0?'-':' ', abs(lower)/10, abs(lower%10));
        }
        break;            
        case SSI_tchs:  // thermostat current heating thresholds
        {
            switch (app_web.thermostat_effective_mode)
            {
            case HVAC_AUTO:
            case HVAC_HEATING_ONLY:
            case HVAC_HEAT_AND_COOL:
                lower = app_web.thermostat_heating_set_point - cfg->thermostat_hysteresis;
                upper = app_web.thermostat_heating_set_point + cfg->thermostat_hysteresis;

                printed = snprintf(pcInsert, iInsertLen, "%c%ld.%ld to %c%ld.%ld %s%s", lower<0?'-':' ', abs(lower)/10, abs(lower%10), upper<0?'-':' ', abs(upper)/10, abs(upper%10), "&deg;", sys->use_archaic_units?"F":"C");
                break;
            default:
            case HVAC_OFF:
            case HVAC_COOLING_ONLY:
            case HVAC_FAN_ONLY:
                printed = snprintf(pcInsert, iInsertLen, "undefined");
                break;                
            }
        }
        break;
        case SSI_tccs:  // thermostat current cooling thresholds
        {
            switch (app_web.thermostat_effective_mode)
            {
            case HVAC_AUTO:
            case HVAC_COOLING_ONLY:
            case HVAC_HEAT_AND_COOL:
                lower = app_web.thermostat_cooling_set_point - cfg->thermostat_hysteresis;
                upper = app_web.thermostat_cooling_set_point + cfg->thermostat_hysteresis;

                printed = snprintf(pcInsert, iInsertLen, "%c%ld.%ld to %c%ld.%ld %s%s", lower<0?'-':' ', abs(lower)/10, abs(lower%10), upper<0?'-':' ', abs(upper)/10, abs(upper%10), "&deg;", sys->use_archaic_units?"F":"C");
                break;
            default:
            case HVAC_OFF:            
            case HVAC_HEATING_ONLY:
            case HVAC_FAN_ONLY:
                printed = snprintf(pcInsert, iInsertLen, "undefined");
                break;                
            }            
        }
        break;   
        case SSI_grids:  // grid status
        {
            switch(app_web.powerwall_grid_status)
            {
                case GRID_DOWN:
                printed = snprintf(pcInsert, iInsertLen, "DOWN");
                break;

                case GRID_UP:
                printed = snprintf(pcInsert, iInsertLen, "UP");
                break;

                default: 
                case GRID_UNKNOWN:
                printed = snprintf(pcInsert, iInsertLen, "UNKNOWN");
                break;                                 
            }                                     
        }
        break;  
        case SSI_batp:  // battery percentage
        {
            printed = snprintf(pcInsert, iInsertLen, "%d.%d", app_web.powerwall_battery_percentage/10, app_web.powerwall_battery_percentage%10);                           
        }
        break;         
        case SSI_tacgpio:  // temperature sensor clock
        {
            if (gpio_valid(cfg->thermostat_temperature_sensor_clock_gpio))
            {
                printed = snprintf(pcInsert, iInsertLen, "%d", cfg->thermostat_temperature_sensor_clock_gpio);
            }
            else
            {
                printed = snprintf(pcInsert, iInsertLen, "none");
            }
        }
        break;  
        case SSI_tadgpio: // temperature sensor data
        {
            if (gpio_valid(cfg->thermostat_temperature_sensor_data_gpio))
            {
                printed = snprintf(pcInsert, iInsertLen, "%d", cfg->thermostat_temperature_sensor_data_gpio);
            }
            else
            {
                printed = snprintf(pcInsert, iInsertLen, "none");
            }
        }
        break; 
        case SSI_tlcgpio: // display clock
        {
            if (gpio_valid(cfg->thermostat_seven_segment_display_clock_gpio))
            {
                printed = snprintf(pcInsert, iInsertLen, "%d", cfg->thermostat_seven_segment_display_clock_gpio);
            }
            else
            {
                printed = snprintf(pcInsert, iInsertLen, "none");
            }
        }
        break; 
        case SSI_tldgpio: // display data
        {
            if (gpio_valid(cfg->thermostat_seven_segment_display_data_gpio))
            {
                printed = snprintf(pcInsert, iInsertLen, "%d", cfg->thermostat_seven_segment_display_data_gpio);
            }
            else
            {
                printed = snprintf(pcInsert, iInsertLen, "none");
            }
        }
        break; 
        case SSI_tbugpio:  // button up
        {
            if (gpio_valid(cfg->thermostat_increase_button_gpio))
            {
                printed = snprintf(pcInsert, iInsertLen, "%d", cfg->thermostat_increase_button_gpio);
            }
            else
            {
                printed = snprintf(pcInsert, iInsertLen, "none");
            }
        }
        break; 
        case SSI_tbdgpio:   // button down
        {
            if (gpio_valid(cfg->thermostat_decrease_button_gpio))
            {
                printed = snprintf(pcInsert, iInsertLen, "%d", cfg->thermostat_decrease_button_gpio);
            }
            else
            {
                printed = snprintf(pcInsert, iInsertLen, "none");
            }
        }
        break; 
        case SSI_tbmgpio:   // button mode
        {
            if (gpio_valid(cfg->thermostat_mode_button_gpio))
            {
                printed = snprintf(pcInsert, iInsertLen, "%d", cfg->thermostat_mode_button_gpio);
            }
            else
            {
                printed = snprintf(pcInsert, iInsertLen, "none");
            }
        }
        break; 
        case SSI_htclm:  // heating to cooling lockuout
        {
            printed = snprintf(pcInsert, iInsertLen, "%d", cfg->heating_to_cooling_lockout_mins);                           
        }
        break;
        case SSI_mhonm:  // minimum heating on time
        {
            printed = snprintf(pcInsert, iInsertLen, "%d", cfg->minimum_heating_on_mins);                           
        }
        break;
        case SSI_mconm:  // minimum cooling on time
        {
            printed = snprintf(pcInsert, iInsertLen, "%d", cfg->minimum_cooling_on_mins);                           
        }
        break;
        case SSI_mhoffm:  // minimum heating off time
        {
            printed = snprintf(pcInsert, iInsertLen, "%d", cfg->minimum_heating_off_mins);                           
        }
        break;
        case SSI_mcoffm:  // minimum cooling off time
        {
            printed = snprintf(pcInsert, iInsertLen, "%d", cfg->minimum_cooling_off_mins);                           
        }
        break;              
        case SSI_hvachys:  // hysteresis
        {
            printed = snprintf(pcInsert, iInsertLen, "%d.%d", cfg->thermostat_hysteresis/10, cfg->thermostat_hysteresis%10);                    
        }
        break;
        case SSI_this1:
        case SSI_this2:
        case SSI_this3:
        case SSI_this4:
        case SSI_this5:
        case SSI_this6:
        case SSI_this7:
        case SSI_this8:
        case SSI_this9:
        case SSI_this10:
        case SSI_this11:
        case SSI_this12:
        case SSI_this13:
        case SSI_this14:
        case SSI_this15:
        case SSI_this16:
        case SSI_this17:
        case SSI_this18:
        case SSI_this19:
        case SSI_this20: 
        case SSI_this21:
        case SSI_this22:
        case SSI_this23:
        case SSI_this24:
        case SSI_this25:
        case SSI_this26:
        case SSI_this27:
        case SSI_this28:
        case SSI_this29:
        case SSI_this30:
        case SSI_this31:
        case SSI_this32:
        case SSI_this33:
        case SSI_this34:
        case SSI_this35:
        case SSI_this36:
        case SSI_this37:
        case SSI_this38:
        case SSI_this39:
        case SSI_this40:
        case SSI_this41:
        case SSI_this42:
        case SSI_this43:
        case SSI_this44:
        case SSI_this45:
        case SSI_this46:
        case SSI_this47:
        case SSI_this48:
        case SSI_this49:
        case SSI_this50:
        case SSI_this51:
        case SSI_this52:
        case SSI_this53:
        case SSI_this54:
        case SSI_this55:
        case SSI_this56:
        case SSI_this57:
        case SSI_this58:
        case SSI_this59:
        case SSI_this60:
        case SSI_this61:
        case SSI_this62:
        case SSI_this63:
        case SSI_this64:
        case SSI_this65:
        case SSI_this66:
        case SSI_this67:
        case SSI_this68:
        case SSI_this69:
        case SSI_this70:
        case SSI_this71:
        case SSI_this72:
        case SSI_this73:
        case SSI_this74:
        case SSI_this75:
        case SSI_this76:
        case SSI_this77:
        case SSI_this78:
        case SSI_this79:
        case SSI_this80:
        case SSI_this81:
        case SSI_this82:
        case SSI_this83:
        case SSI_this84:
        case SSI_this85:
        case SSI_this86:
        case SSI_this87:
        case SSI_this88:
        case SSI_this89:
        case SSI_this90:
        case SSI_this91:
        case SSI_this92:
        case SSI_this93:
        case SSI_this94:
        case SSI_this95:
        case SSI_this96:
        case SSI_this97:
        case SSI_this98:
        case SSI_this99:
        case SSI_this100:                                       
        // temperature history
        {
            printed = print_temperature_history(pcInsert, iInsertLen, (iIndex-SSI_this1)*4, 4);                                   
        }         
        break;   
        case SSI_disbri: // display brightness
        {
            printed = snprintf(pcInsert, iInsertLen, "%d", cfg->thermostat_display_brightness);
        }
        break;
        case SSI_ttma:  // thermostat temperature moving average
        {
            printed = snprintf(pcInsert, iInsertLen, "%d", app_web.thermostat_temperature_moving_average);                           
        }
        break;
        case SSI_ttgrd:  // thermostat temperature gradient
        {
            printed = snprintf(pcInsert, iInsertLen, "%d", app_web.thermostat_temperature_gradient);                           
        }
        break;
        case SSI_ttpred:  // thermostat temperature prediction (samples until target reached)
        {
            printed = snprintf(pcInsert, iInsertLen, "%d", app_web.thermostat_temperature_prediction);                           
        }
        break;    
        case SSI_disdig:  // display number of digits
        {
            printed = snprintf(pcInsert, iInsertLen, "%d", cfg->thermostat_display_num_digits);                           
        }
        break;           
        
#endif
        case SSI_anip: // anemometer ip address           
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", cfg->anemometer_remote_ip); 
        }
        break;       
        case SSI_anen: // anemometer enable
        {
            printed = snprintf(pcInsert, iInsertLen, "%s", cfg->anemometer_remote_enable?"checked":""); 
        }
        break;   
    
                                 

         // *** application  SSI end ***
        /************************************************************************************************/

        default:
        {
            printed = snprintf(pcInsert, iInsertLen, "Unhandled SSI tag");    
        }
        break;                 
    }


    return ((u16_t)printed);
}



