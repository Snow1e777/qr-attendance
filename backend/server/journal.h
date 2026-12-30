#pragma once
#include "http.h"

namespace web {
void addJournal(WebApp &app, auth::Auth &accounts, const string &address, bool wifi);
}
