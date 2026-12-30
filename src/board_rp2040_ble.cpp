// Bluetooth for Pico W and Pico 2 W. In its own file because the headers of
// BTstack and TinyUSB define the same names.
#ifdef ARDUINO_ARCH_RP2040
#include "board.h"

#if HAS_BLE
#include <BluetoothLock.h>
#include <LocklessQueue.h>
#include <ble.h>
#include <ble/att_db_util.h>
#include <btstack.h>

// The callbacks run in an interrupt. The main loop must hold a BluetoothLock
// when it calls BTstack.
static volatile hci_con_handle_t bleConnection = HCI_CON_HANDLE_INVALID;
static volatile bool bleListening = false;
static uint16_t bleIo = 0;  // the client's on/off switch for notifications is bleIo + 1
static LocklessQueue<uint8_t>* bleInbox = nullptr;

static void bleEvent(uint8_t type, uint16_t, uint8_t* packet, uint16_t) {
  if (type != HCI_EVENT_PACKET) {
    return;
  }
  switch (hci_event_packet_get_type(packet)) {
    case HCI_EVENT_META_GAP:
      if (hci_event_gap_meta_get_subevent_code(packet) == GAP_SUBEVENT_LE_CONNECTION_COMPLETE && !gap_subevent_le_connection_complete_get_status(packet)) {
        bleListening = false;
        bleConnection = gap_subevent_le_connection_complete_get_connection_handle(packet);
        // ask for 11.25 to 15 ms between transfers, the fastest that Apple allows
        gap_request_connection_parameter_update(bleConnection, 9, 12, 0, 400);
      }
      break;
    case HCI_EVENT_DISCONNECTION_COMPLETE:  // BTstack then advertises again
      bleListening = false;
      bleConnection = HCI_CON_HANDLE_INVALID;
      break;
    case SM_EVENT_JUST_WORKS_REQUEST:
      sm_just_works_confirm(sm_event_just_works_request_get_handle(packet));
      break;
  }
}

static uint16_t bleOnRead(hci_con_handle_t, uint16_t handle, uint16_t offset, uint8_t* out, uint16_t size) {
  if (handle == bleIo + 1) {
    return att_read_callback_handle_little_endian_16(bleListening, offset, out, size);
  }
  return 0;  // the standard wants an empty answer
}

static int bleOnWrite(hci_con_handle_t, uint16_t handle, uint16_t mode, uint16_t, uint8_t* data, uint16_t len) {
  if (mode != ATT_TRANSACTION_MODE_NONE) {
    return 0;
  }
  if (handle == bleIo + 1 && len >= 2) {
    bleListening = data[0] & 1;
  } else if (handle == bleIo) {
    static uint8_t packet[512];
    len = len < sizeof(packet) ? len : sizeof(packet);
    memcpy(packet, data, len);
    len = bleUnpack(packet, len);
    for (int i = 0; i < len; i++) {
      bleInbox->write(packet[i]);
    }
  }
  return 0;
}

extern bool __isPicoW;  // from the core: the radio is really there

void bleBegin() {
  if (!__isPicoW) {
    return;
  }
  // these two ids are fixed by the Bluetooth MIDI standard
  static const uint8_t SERVICE[] = {0x03, 0xB8, 0x0E, 0x5A, 0xED, 0xE8, 0x4B, 0x33, 0xA7, 0x51, 0x6C, 0xE3, 0x4E, 0xC4, 0xC7, 0x00};
  static const uint8_t IO[] = {0x77, 0x72, 0xE5, 0xDB, 0x38, 0x68, 0x41, 0x12, 0xA1, 0xA9, 0xF2, 0x66, 0x9D, 0x10, 0x6B, 0xF3};
  // BTstack keeps pointers to these. The name does not fit beside the id.
  static uint8_t advert[3 + 2 + sizeof(SERVICE)] = {2, BLUETOOTH_DATA_TYPE_FLAGS, 6, 1 + sizeof(SERVICE), BLUETOOTH_DATA_TYPE_COMPLETE_LIST_OF_128_BIT_SERVICE_CLASS_UUIDS};
  static uint8_t scan[] = {10, BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME, 'T', 'h', 'e', 'r', 'e', 'm', 'i', 'd', 'i'};
  static btstack_packet_callback_registration_t hciEvents, smEvents;
  for (size_t i = 0; i < sizeof(SERVICE); i++) {
    advert[5 + i] = SERVICE[sizeof(SERVICE) - 1 - i];
  }
  bleInbox = new LocklessQueue<uint8_t>(2048);

  BluetoothLock lock;
  l2cap_init();
  sm_init();
  // Pairing is optional and never asks for a code. Windows wants it.
  sm_set_io_capabilities(IO_CAPABILITY_NO_INPUT_NO_OUTPUT);
  sm_set_authentication_requirements(SM_AUTHREQ_BONDING | SM_AUTHREQ_SECURE_CONNECTION);
  hciEvents.callback = smEvents.callback = bleEvent;
  hci_add_event_handler(&hciEvents);
  sm_add_event_handler(&smEvents);

  att_db_util_init();
  att_db_util_add_service_uuid16(GAP_SERVICE_UUID);
  att_db_util_add_characteristic_uuid16(GAP_DEVICE_NAME_UUID, ATT_PROPERTY_READ, ATT_SECURITY_NONE, ATT_SECURITY_NONE, scan + 2, sizeof(scan) - 2);
  att_db_util_add_service_uuid128(SERVICE);
  bleIo = att_db_util_add_characteristic_uuid128(IO, ATT_PROPERTY_READ | ATT_PROPERTY_WRITE_WITHOUT_RESPONSE | ATT_PROPERTY_NOTIFY | ATT_PROPERTY_DYNAMIC, ATT_SECURITY_NONE, ATT_SECURITY_NONE, nullptr, 0);
  att_server_init(att_db_util_get_address(), bleOnRead, bleOnWrite);

  bd_addr_t anyone = {0};
  gap_advertisements_set_params(0x30, 0x30, 0, 0, anyone, 7, 0);
  gap_advertisements_set_data(sizeof(advert), advert);
  gap_scan_response_set_data(sizeof(scan), scan);
  gap_advertisements_enable(1);
  hci_power_control(HCI_POWER_ON);  // finishes in the background
}
bool bleReady() {
  return bleListening;
}
size_t bleMax() {
  BluetoothLock lock;
  uint16_t mtu = att_server_get_mtu(bleConnection);
  return mtu > 23 ? mtu - 3 : 20;
}
bool bleWrite(const uint8_t* data, size_t len) {
  BluetoothLock lock;
  return bleListening && att_server_notify(bleConnection, bleIo, data, len) == ERROR_CODE_SUCCESS;
}
size_t bleRead(uint8_t* data, size_t max) {
  size_t n = 0;
  while (bleInbox && n < max && bleInbox->read(&data[n])) {
    n++;
  }
  return n;
}
#endif
#endif
