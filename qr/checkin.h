#pragma once
#include "http.h"
#include "qr.hpp"

namespace web {
using std::to_string;

inline response showCode(qr_attendance::Module& qr, int id, const string& origin, bool local_only) {
    string lesson_id = to_string(id);
    string lesson_link = origin + "/checkin/" + lesson_id;
    qr_attendance::Image image = qr.current(lesson_id, lesson_link);

    response result(200, std::move(image.png));
    result.set_header("Content-Type", "image/png");

    if (local_only) {
        result.set_header("X-QR-Local", "1");
    }
    else {
        result.set_header("X-Student-URL", origin + "/student");
    }

    result.set_header("X-Session-Code", lesson_id + "." + image.token);
    result.set_header("X-Manual-Code", displayCode(id, image.manualCode));
    result.set_header("X-QR-Refresh-Ms", to_string(image.refresh_in.count()));

    return result;
}

}
