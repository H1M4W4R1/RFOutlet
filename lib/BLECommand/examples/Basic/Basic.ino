/* BLECommand example
 * Author: H1M4W4R1
 */

#include <Arduino.h>
#include <BluetoothCommandAPI.h>

void on_start(const char *const *data)
{
    BluetoothCommandAPI::send("OK");
}

void on_rotate(const char *const *data)
{
    if ((data == NULL) || (data[0] == NULL) || (data[1] != NULL))
    {
        BluetoothCommandAPI::send("ERR");
        return;
    }

    const char *const response_data[] = {data[0]};
    BluetoothCommandAPI::send("Rotate", response_data, 1u);
}

void setup()
{
    if (BluetoothCommandAPI::begin("BLECommand") != bluetooth_command_result_ok)
    {
        return;
    }

    BluetoothCommandAPI::register_command("Start", on_start);
    BluetoothCommandAPI::register_command("Rotate", on_rotate);
}

void loop()
{
    BluetoothCommandAPI::loop();
}
