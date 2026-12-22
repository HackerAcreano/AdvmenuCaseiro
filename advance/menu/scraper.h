/*
 * This file is part of the Advance project.
 *
 * ScreenScraper.fr Integration for AdvanceMENU Plus.
 */

#ifndef __SCRAPER_H
#define __SCRAPER_H

#include "mconfig.h"
#include <string>

bool scraper_is_running();
void scraper_set_running(bool running);

int run_scraper(config_state& rs);
int run_scrappermenu(config_state& rs);
bool scraper_has_credentials(const config_state& rs);
std::string scraper_credentials_format_value(const std::string& value);
std::string scraper_credentials_decode(const std::string& stored);
bool run_scraper_credentials_dialog(config_state& rs);
bool scraper_credentials_set(config_state& rs, const std::string& user, const std::string& pass);

#endif
