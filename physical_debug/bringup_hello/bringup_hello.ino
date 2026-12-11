// Controller-Board Control Rev A — bring-up firmware
// Prints chip identity over native USB (USB-Serial/JTAG) every second.
// If this output appears, the bootloader, partition table, and app are booting properly.

#include <Arduino.h>
#include <esp_chip_info.h>
#include <esp_flash.h>
#include <esp_mac.h>

void setup() {
  Serial.begin(115200);
  delay(1500);  // allow time for host to open /dev/ttyACM0
}

void loop() {
  esp_chip_info_t info;
  esp_chip_info(&info);

  uint32_t flash_size = 0;
  esp_flash_get_size(NULL, &flash_size);

  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);

  Serial.printf("[Controller-Board bring-up] %s rev v%d.%d, %d cores, %lu MHz | flash %lu MB | PSRAM %s | "
                "MAC %02x:%02x:%02x:%02x:%02x:%02x | uptime %lu s\n",
                ESP.getChipModel(), info.revision / 100, info.revision % 100, info.cores,
                (unsigned long)ESP.getCpuFreqMHz(), (unsigned long)(flash_size >> 20),
                psramFound() ? "yes" : "no", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5],
                (unsigned long)(millis() / 1000));
  delay(1000);
}
