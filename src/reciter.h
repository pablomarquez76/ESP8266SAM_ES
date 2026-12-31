/*
  ESP8266SAM_ES
  Port of SAM to the ESP8266 in spanish
  
  Copyright (C) 2022  Juan Pablo Marquez
  This program is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.
  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.
  You should have received a copy of the GNU General Public License
  along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

// 0 AR (Argentina y Uruguay)  1 ES (España)  2 OT (otros)
uint8_t regionN = 0;

static inline char mayus(char c) {
  return (c >= 'a' && c <= 'z') ? c - 32 : c;
}
static inline bool esFuerte(char c) {
  return c == 'A' || c == 'E' || c == 'O';
}
static inline bool esVocal(char c) {
  return esFuerte(c) || c == 'I' || c == 'U';
}
static inline bool finPalabra(char c) {
  return c == 0 || strchr(" -,;.?!\r\n", c) != nullptr;
}

// Segundo byte UTF-8 (después de 0xC3): índice 0..4 para Á É Í Ó Ú, o -1
static int tilde(uint8_t c) {
  switch (c | 0x20) {  // unifica mayúscula y minúscula
    case 0xA1: return 0;
    case 0xA9: return 1;
    case 0xAD: return 2;
    case 0xB3: return 3;
    case 0xBA: return 4;
    default: return -1;
  }
}

// ¿Sigue una E o una I (con o sin tilde)?
static bool sigueEI(const char* s) {
  char c = mayus(s[0]);
  if (c == 'E' || c == 'I') return true;
  if ((uint8_t)c != 0xC3) return false;
  int t = tilde(s[1]);
  return t == 1 || t == 2;
}

// Posición de la vocal acentuada de una palabra SIN tilde (-1 si no corresponde).
// Recorre la palabra una sola vez, contando núcleos silábicos.
static int posicionAcento(const char* p) {
  int ult = -1, ant = -1;
  bool enNucleo = false, tieneFuerte = false;
  char prev = 0, ultimo = 0;
  int i = 0;
  for (; !finPalabra(p[i]); i++) {
    char c = mayus(p[i]);
    if ((uint8_t)c == 0xC3 && tilde(p[i + 1]) >= 0) return -1;  // ya tiene tilde
    bool uMuda = c == 'U' && (prev == 'Q' || prev == 'G') && sigueEI(p + i + 1);
    if (esVocal(c) && !uMuda) {
      bool fuerte = esFuerte(c);
      if (!enNucleo || (fuerte && tieneFuerte)) {  // sílaba nueva o hiato
        ant = ult;
        ult = i;
        tieneFuerte = fuerte;
      } else if (fuerte || !tieneFuerte) {  // diptongo
        ult = i;
        tieneFuerte = fuerte;
      }
      enNucleo = true;
    } else {
      enNucleo = false;
    }
    prev = ultimo = c;
  }
  return (ultimo == 'N' || ultimo == 'S' || esVocal(ultimo)) ? ant : ult;
}

// Reemplaza cada letra aislada (entre separadores) por su nombre.
// Devuelve false si el texto expandido no entró completo.
static bool expandirLetras(const char* txt, char* out, size_t max) {
  // A..Z. nullptr = se deja igual (A, E, O, U ya suenan bien; Y se trata aparte)
  static const char* const NOMBRE[26] = {
    nullptr, "bé", "cé", "dé", nullptr, "efe", "gé", "hache", "í", "jota",
    "ká", "ele", "eme", "ene", nullptr, "pé", "cú", "erre", "ese", "té",
    nullptr, "vé", "doble vé", "equis", nullptr, "zeta"
  };

  size_t n = 0;
  for (size_t i = 0; txt[i];) {
    const char c = mayus(txt[i]);
    const uint8_t b = txt[i + 1];
    const bool esEnie = (uint8_t)c == 0xC3 && (b | 0x20) == 0xB1;
    const size_t largo = esEnie ? 2 : 1;  // la ñ ocupa 2 bytes
    const bool aislada = (i == 0 || finPalabra(txt[i - 1])) && finPalabra(txt[i + largo]);
    const char* nombre = nullptr;

    if (aislada && esEnie) nombre = "eñe";
    else if (aislada && c >= 'A' && c <= 'Z') {
      nombre = NOMBRE[c - 'A'];
      if (c == 'V' && regionN == 1) nombre = "uve";
      if (c == 'W' && regionN == 1) nombre = "uve doble";
      if (c == 'Y') {
        // Seguida de otra palabra es la conjunción ("vos y yo").
        // Se deletrea si no le sigue ninguna ("la y", "x, y, z").
        size_t j = i + 1;
        while (txt[j] == ' ') j++;
        if (finPalabra(txt[j])) nombre = "i griega";
      }
    }

    const char* origen = nombre ? nombre : txt + i;
    const size_t len = nombre ? strlen(nombre) : largo;
    if (n + len >= max) {
      out[n] = 0;
      return false;
    }
    memcpy(out + n, origen, len);
    n += len;
    i += largo;
  }
  out[n] = 0;
  return true;
}

// fonema: buffer de salida de tamaño max. Siempre queda terminado en 0.
// Devuelve false si el texto no entró completo.
bool textoAFonemas(const char* txt, char* fonema) {
  static const size_t max = 256;
  static const char* const VOCAL_TILDE[] = { "AA4", "EH4", "IY4", "OH4", "UW4" };
  static const char* const DIGITO[] = {
    nullptr, "UW4NOH ", "DHOH4S ", "TTAXDXEHS ", "KUWAA4TTAXDXOH ",
    nullptr, "SEH4IYS ", "SIYEH4TTEH ", "OH4CHOH ", "NUWEH4VEH "
  };

  if (max == 0) return false;
  char expandido[256];
  const bool completo = expandirLetras(txt, expandido, sizeof(expandido));
  txt = expandido;
  size_t n = 0;
  bool entra = true;
  auto poner = [&](const char* s) {
    size_t len = strlen(s);
    if (entra && n + len < max) {
      memcpy(fonema + n, s, len);
      n += len;
    } else {
      entra = false;
    }
  };

  const char* seseo = regionN == 1 ? "TH" : "S";
  const char* yeismo = regionN == 0 ? "SH" : "Y";
  bool inicio = true;
  int acento = -1;

  for (int i = 0; txt[i] && entra; i++) {
    const char c = mayus(txt[i]);
    const char sig = mayus(txt[i + 1]);
    const bool separador = finPalabra(c);

    if (!separador && inicio) {
      int p = posicionAcento(txt + i);
      acento = p < 0 ? -1 : i + p;
    }
    inicio = separador;
    const int actual = i;

    switch (c) {
      case 'A': poner("AA"); break;
      case 'E': poner("EH"); break;
      case 'I': poner("IY"); break;
      case 'O': poner("OH"); break;
      case 'U': poner("UW"); break;
      case 'D': poner("DH"); break;
      case 'T': poner("TT"); break;
      case 'X': poner("KS"); break;
      case 'J': poner("/X"); break;
      case 'Z': poner(seseo); break;

      case 'B':
      case 'F':
      case 'K':
      case 'M':
      case 'P':
      case 'V':
      case 'W':
      case '-':
      case ',':
      case '.':
      case '?':
        {
          const char s[] = { c, 0 };
          poner(s);
          break;
        }

      case ' ': poner(" "); break;
      case 'S': poner("S"); break;
      case 'N': poner("N"); break;
      case 'R':
        {
          const char ant = i ? mayus(txt[i - 1]) : ' ';
          if (sig == 'R' || finPalabra(ant) || strchr("NLS", ant)) {
            poner("DXAX");  // vibrante: "rr"
            if (sig == 'R') i++;
          } else {
            if (strchr("BCDFGKPT", ant)) poner("AX");  // pra, tre, cri...
            poner("DX");                               // vibrante simple
          }
          break;
        }

      case 'L':
        if (sig == 'L') {
          poner(yeismo);
          i++;
        } else poner("L");
        break;

      case 'C':
        if (sigueEI(txt + i + 1)) poner(seseo);
        else if (sig == 'H') {
          poner("CH");
          i++;
        } else poner("K");
        break;

      case 'G':
        if (sigueEI(txt + i + 1)) poner("/X");
        else {
          poner("G");
          if (sig == 'U' && sigueEI(txt + i + 2)) i++;  // U muda
        }
        break;

      case 'Q':
        poner("K");
        if (sig == 'U' && sigueEI(txt + i + 2)) i++;
        break;

      case 'Y':
        if (esVocal(sig) || ((uint8_t)sig == 0xC3 && tilde(txt[i + 2]) >= 0)) poner(yeismo);
        else poner("IY");
        break;

      case ';':
      case '!': poner("."); break;
      case '\r':
      case '\n': poner(" "); break;

      case '0':
        poner(seseo);
        poner("EH4ROH ");
        break;
      case '5':
        poner(seseo);
        poner("IY4NKOH ");
        break;
      case '1':
      case '2':
      case '3':
      case '4':
      case '6':
      case '7':
      case '8':
      case '9': poner(DIGITO[c - '0']); break;

      case '\xC3':
        {
          const uint8_t b = txt[i + 1];
          if (!b) break;  // UTF-8 cortado
          const int t = tilde(b);
          if (t >= 0) poner(VOCAL_TILDE[t]);
          else if ((b | 0x20) == 0xB1) poner("NIY");  // Ñ
          else if ((b | 0x20) == 0xBC) poner("UW");   // Ü
          i++;
          break;
        }
    }
    if (actual == acento) poner("4");
  }

  fonema[n] = 0;
  return entra && completo;
}
