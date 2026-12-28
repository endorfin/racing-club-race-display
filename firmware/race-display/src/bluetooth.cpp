#include "bluetooth.h"

#include <NimBLEDevice.h>

#define NAME "Race-Display"
// Lap timers use …CCA9A, readers and lap counters …CCA9E, the starting light …CCA9F.
#define SERVICE_UUID "6E400001-B5A3-F393-E0A9-E50E24DCCA9D"
#define RX_UUID "6E400002-B5A3-F393-E0A9-E50E24DCCA9D"
#define TX_UUID "6E400003-B5A3-F393-E0A9-E50E24DCCA9D"
#define WAITING_MAX 24

static QueueHandle_t commands;
static NimBLECharacteristic *tx;
static volatile bool connected;

class ServerEvents : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer *, NimBLEConnInfo &) override { connected = true; }
  void onDisconnect(NimBLEServer *, NimBLEConnInfo &, int) override { connected = false; }
};

// Only stores the command; the loop carries it out. One that is lost here shows in the count of CMD_COMMIT.
class RxEvents : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic *characteristic, NimBLEConnInfo &) override {
    NimBLEAttValue value = characteristic->getValue();
    char command[COMMAND_MAX + 1];
    if (value.size() == 0 || value.size() > COMMAND_MAX) return;
    memcpy(command, value.data(), value.size());
    command[value.size()] = 0;
    xQueueSend(commands, command, 0);
  }
};

static ServerEvents serverEvents;
static RxEvents rxEvents;

void bluetoothStart() {
  if (!commands) commands = xQueueCreate(WAITING_MAX, COMMAND_MAX + 1);
  NimBLEDevice::init(NAME);
  NimBLEDevice::setMTU(COMMAND_MAX + 3);
  NimBLEServer *server = NimBLEDevice::createServer();
  server->setCallbacks(&serverEvents, false);
  server->advertiseOnDisconnect(true);
  NimBLEService *service = server->createService(SERVICE_UUID);
  service->createCharacteristic(RX_UUID, NIMBLE_PROPERTY::WRITE)->setCallbacks(&rxEvents);
  tx = service->createCharacteristic(TX_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
  server->start();
  NimBLEAdvertising *advertising = NimBLEDevice::getAdvertising();
  advertising->enableScanResponse(true);
  advertising->addServiceUUID(SERVICE_UUID);
  advertising->setName(NAME);
  printf("bluetooth: %s\r\n", advertising->start() ? "ready" : "failed");
}

void bluetoothStop() {
  tx = nullptr;
  NimBLEDevice::deinit(true);
  connected = false;
}

bool bluetoothConnected() { return connected; }

bool bluetoothTake(char *command) { return xQueueReceive(commands, command, 0) == pdTRUE; }

void bluetoothSend(const char *answer) {
  if (!connected || !tx) return;
  tx->setValue(answer);
  tx->notify();
}
