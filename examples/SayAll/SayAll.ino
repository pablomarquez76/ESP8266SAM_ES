#include "lector.h"
// Initial setup
void setup() {
  Serial.begin(115200);
  out = new AudioOutputInternalDAC();  // ESP32 pin 25
  out->begin();
}
// Main loop
void loop() {
  if (Serial.available() > 0) {
    String texto = Serial.readString();
    decirTextoYNumeros(texto);
  }
}
