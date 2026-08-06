#include "sys_ble.h"

#include "BluetoothCommandAPI.h"
#include "fw_session.h"

#include <assert.h>

static const char *const SYS_BLE_DEVICE_NAME = "OST-RFO";
static const char *const SYS_BLE_SERVICE_UUID = "ae615000-0000-4000-8000-12670255c8fa";
static const char *const SYS_BLE_TX_UUID = "ae615000-0001-4000-8000-12670255c8fa";
static const char *const SYS_BLE_RX_UUID = "ae615000-0002-4000-8000-12670255c8fa";
static const char *const SYS_BLE_NX_UUID = "ae615000-0003-4000-8000-12670255c8fa";
static const char *const SYS_BLE_COMMAND_LIMIT = "SessionMaxTimeSeconds";
static const char *const SYS_BLE_COMMAND_STATUS = "SessionActiveStatus";
static const char *const SYS_BLE_COMMAND_TIME = "SessionCurrentTimeSeconds";
static const char *const SYS_BLE_COMMAND_OK = "OK";
static const char *const SYS_BLE_COMMAND_ERROR = "ERR";
static const char *const SYS_BLE_ERROR_BAD_ARGUMENT = "bad_argument";
static const char *const SYS_BLE_ERROR_BAD_LIMIT = "bad_limit";
static const char *const SYS_BLE_ERROR_OUTPUT = "output_error";
static const uint32_t SYS_BLE_NOTIFY_PERIOD_MS = 1000UL;
static const size_t SYS_BLE_U32_STRING_SIZE = 11U;
static const size_t SYS_BLE_U32_MAX_DIGITS = 10U;

static uint32_t g_last_time_notify_ms = 0UL;
static uint32_t g_last_elapsed_seconds = UINT32_MAX;
static uint8_t g_last_status_value = UINT8_MAX;
static bool g_ble_initialized = false;

static void sys_ble_check_send_result(bluetooth_command_result_t result)
{
    assert(result >= bluetooth_command_result_ok);
    assert(result <= bluetooth_command_result_transmit_buffer_full);

    if (result != bluetooth_command_result_ok)
    {
        assert((result == bluetooth_command_result_not_connected) ||
               (result == bluetooth_command_result_transmit_buffer_full));
    }
}

static void sys_ble_send_ok(void)
{
    const bluetooth_command_result_t result = BluetoothCommandAPI::send(SYS_BLE_COMMAND_OK);

    assert(SYS_BLE_COMMAND_OK != nullptr);
    sys_ble_check_send_result(result);
}

static void sys_ble_send_error(const char *error_type)
{
    const char *const data[] = {error_type};
    const bluetooth_command_result_t result = BluetoothCommandAPI::send(SYS_BLE_COMMAND_ERROR, data, 1U);

    assert(error_type != nullptr);
    assert(error_type[0] != '\0');
    sys_ble_check_send_result(result);
}

static void sys_ble_send_value(const char *command, const char *value, bool notification)
{
    const char *const data[] = {value};
    bluetooth_command_result_t result = bluetooth_command_result_invalid_argument;

    assert(command != nullptr);
    assert(value != nullptr);

    if (notification)
    {
        result = BluetoothCommandAPI::notify(command, data, 1U);
    }
    else
    {
        result = BluetoothCommandAPI::send(command, data, 1U);
    }

    sys_ble_check_send_result(result);
}

static bool sys_ble_parse_u32(const char *text, uint32_t *value)
{
    uint32_t parsed_value = 0UL;
    bool parsed = true;

    assert(text != nullptr);
    assert(value != nullptr);

    if ((text == nullptr) || (value == nullptr) || (text[0] == '\0'))
    {
        return false;
    }

    for (size_t index = 0U; index < SYS_BLE_U32_MAX_DIGITS; ++index)
    {
        const char character = text[index];

        if (character == '\0')
        {
            *value = parsed_value;
            return parsed;
        }

        if ((character < '0') || (character > '9'))
        {
            parsed = false;
        }
        else
        {
            const uint32_t digit = static_cast<uint32_t>(character - '0');
            if (parsed_value > ((UINT32_MAX - digit) / 10UL))
            {
                parsed = false;
            }
            else
            {
                parsed_value = (parsed_value * 10UL) + digit;
            }
        }
    }

    return false;
}

static bool sys_ble_has_one_value(const char *const *data)
{
    assert(data != nullptr);
    assert(BLUETOOTH_COMMAND_API_MAX_DATA_FIELDS > 0U);

    return (data != nullptr) && (data[0] != nullptr) && (data[1] == nullptr);
}

static void sys_ble_handle_limit(const char *const *data)
{
    uint32_t limit_seconds = 0UL;
    char response[SYS_BLE_U32_STRING_SIZE] = {0};
    FwSessionStatus session_status = FW_SESSION_STATUS_OK;

    assert(data != nullptr);
    assert(SYS_BLE_COMMAND_LIMIT != nullptr);

    if (data[0] == nullptr)
    {
        const int length = snprintf(response, sizeof(response), "%lu", static_cast<unsigned long>(fw_session_get_time_limit_seconds()));
        assert((length > 0) && (length < static_cast<int>(sizeof(response))));
        sys_ble_send_value(SYS_BLE_COMMAND_LIMIT, response, false);
    }
    else if (!sys_ble_has_one_value(data))
    {
        sys_ble_send_error(SYS_BLE_ERROR_BAD_ARGUMENT);
    }
    else if (!sys_ble_parse_u32(data[0], &limit_seconds))
    {
        sys_ble_send_error(SYS_BLE_ERROR_BAD_LIMIT);
    }
    else
    {
        session_status = fw_session_set_time_limit_seconds(limit_seconds);
        if (session_status == FW_SESSION_STATUS_OK)
        {
            sys_ble_send_ok();
        }
        else
        {
            assert(session_status == FW_SESSION_STATUS_BAD_LIMIT);
            sys_ble_send_error(SYS_BLE_ERROR_BAD_LIMIT);
        }
    }
}

static void sys_ble_handle_status(const char *const *data)
{
    const char *const response_data[] = {fw_session_is_active() ? "1" : "0"};
    FwSessionStatus session_status = FW_SESSION_STATUS_OK;

    assert(data != nullptr);
    assert(SYS_BLE_COMMAND_STATUS != nullptr);

    if (data[0] == nullptr)
    {
        sys_ble_send_value(SYS_BLE_COMMAND_STATUS, response_data[0], false);
    }
    else if (!sys_ble_has_one_value(data))
    {
        sys_ble_send_error(SYS_BLE_ERROR_BAD_ARGUMENT);
    }
    else if ((data[0][0] != '0') && (data[0][0] != '1'))
    {
        sys_ble_send_error(SYS_BLE_ERROR_BAD_ARGUMENT);
    }
    else if (data[0][1] != '\0')
    {
        sys_ble_send_error(SYS_BLE_ERROR_BAD_ARGUMENT);
    }
    else
    {
        session_status = fw_session_set_active(data[0][0] == '1');
        if (session_status == FW_SESSION_STATUS_OK)
        {
            sys_ble_send_ok();
        }
        else
        {
            assert(session_status == FW_SESSION_STATUS_OUTPUT_ERROR);
            sys_ble_send_error(SYS_BLE_ERROR_OUTPUT);
        }
    }
}

static void sys_ble_handle_time(const char *const *data)
{
    char response[SYS_BLE_U32_STRING_SIZE] = {0};
    const int length = snprintf(response, sizeof(response), "%lu", static_cast<unsigned long>(fw_session_get_elapsed_seconds()));

    assert(data != nullptr);
    assert(SYS_BLE_COMMAND_TIME != nullptr);

    if (data[0] != nullptr)
    {
        sys_ble_send_error(SYS_BLE_ERROR_BAD_ARGUMENT);
    }
    else
    {
        assert((length > 0) && (length < static_cast<int>(sizeof(response))));
        sys_ble_send_value(SYS_BLE_COMMAND_TIME, response, false);
    }
}

static SysBleStatus sys_ble_register_command(const char *name, bluetooth_command_handler_t handler)
{
    const bluetooth_command_result_t result = BluetoothCommandAPI::register_command(name, handler);

    assert(name != nullptr);
    assert(handler != nullptr);

    if (result != bluetooth_command_result_ok)
    {
        assert(result == bluetooth_command_result_full);
        return SYS_BLE_STATUS_COMMAND_REGISTRATION_ERROR;
    }

    return SYS_BLE_STATUS_OK;
}

SysBleStatus sys_ble_init(void)
{
    SysBleStatus status = SYS_BLE_STATUS_OK;
    bluetooth_command_result_t result = bluetooth_command_result_invalid_argument;

    assert(!g_ble_initialized);
    assert(SYS_BLE_NOTIFY_PERIOD_MS == 1000UL);

    result = BluetoothCommandAPI::begin(SYS_BLE_DEVICE_NAME, SYS_BLE_SERVICE_UUID, SYS_BLE_TX_UUID, SYS_BLE_RX_UUID, SYS_BLE_NX_UUID);
    if (result != bluetooth_command_result_ok)
    {
        assert(result == bluetooth_command_result_not_started);
        return SYS_BLE_STATUS_COMMAND_API_ERROR;
    }

    status = sys_ble_register_command(SYS_BLE_COMMAND_LIMIT, sys_ble_handle_limit);
    if (status == SYS_BLE_STATUS_OK)
    {
        status = sys_ble_register_command(SYS_BLE_COMMAND_STATUS, sys_ble_handle_status);
    }
    if (status == SYS_BLE_STATUS_OK)
    {
        status = sys_ble_register_command(SYS_BLE_COMMAND_TIME, sys_ble_handle_time);
    }

    g_ble_initialized = (status == SYS_BLE_STATUS_OK);
    return status;
}

SysBleStatus sys_ble_poll(void)
{
    const uint8_t status_value = static_cast<uint8_t>(fw_session_is_active() ? 1U : 0U);
    const uint32_t elapsed_seconds = fw_session_get_elapsed_seconds();
    const uint32_t now_ms = millis();
    char value[SYS_BLE_U32_STRING_SIZE] = {0};

    assert(g_ble_initialized);
    assert(status_value <= 1U);

    BluetoothCommandAPI::loop();

    if (status_value != g_last_status_value)
    {
        sys_ble_send_value(SYS_BLE_COMMAND_STATUS, status_value == 1U ? "1" : "0", true);
        g_last_status_value = status_value;
    }

    if (((now_ms - g_last_time_notify_ms) >= SYS_BLE_NOTIFY_PERIOD_MS) ||
        (elapsed_seconds != g_last_elapsed_seconds))
    {
        const int length = snprintf(value, sizeof(value), "%lu", static_cast<unsigned long>(elapsed_seconds));
        assert((length > 0) && (length < static_cast<int>(sizeof(value))));
        sys_ble_send_value(SYS_BLE_COMMAND_TIME, value, true);
        g_last_time_notify_ms = now_ms;
        g_last_elapsed_seconds = elapsed_seconds;
    }

    return SYS_BLE_STATUS_OK;
}
