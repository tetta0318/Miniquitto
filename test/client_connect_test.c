#include <stdio.h>
#include "../client/client.h"

#define HOST "127.0.0.1"
#define PORT 1883

int main() {
    mqtt_client *client = mqtt_client_init(); 

    mqtt_client_connect_options options = {0};
    options.host = HOST;
    options.port = PORT;
    options.keep_alive = 60;
    options.identifier = "12345";
    options.clean_session = false;
    
    mqtt_client_connect_result result;
    result = mqtt_client_connect(client, options);
    
    mqtt_client_disconnect(client);
    mqtt_client_destroy(client);
    
    return 0;
}