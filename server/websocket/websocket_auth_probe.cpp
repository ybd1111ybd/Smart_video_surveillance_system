#include <iostream>

#include "websocket/websocket_auth.h"

int main() {
    const std::string token = "secret value/+?&";
    if (!svss::websocketRequestAuthorized("/events", "Bearer " + token, token)) return 1;
    if (!svss::websocketRequestAuthorized(
            "/events?access_token=secret%20value%2F%2B%3F%26", "", token)) return 2;
    if (svss::websocketRequestAuthorized("/events?access_token=wrong", "", token)) return 3;
    if (svss::websocketRequestAuthorized("/events?access_token=%XX", "", token)) return 4;
    if (!svss::websocketRequestAuthorized("/events", "", "")) return 5;
    std::cout << "WebSocket auth probe passed: bearer, query, rejection, optional mode\n";
    return 0;
}
