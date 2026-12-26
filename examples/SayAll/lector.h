#include <Arduino.h>
#include <ESP8266SAM_ES.h>
#include <AudioOutputInternalDAC.h>

AudioOutputInternalDAC *out = NULL;  // inicializar antes de hablar (p. ej. en setup)

static const size_t MAX_TEXTO = 60;  // incluye el '\0'

static const char *const UNIDADES[] = { "un", "dós", "trés", "cuatro", "cinco", "séis", "siete", "ocho", "nueve" };
static const char *const DIECES[] = { "diez", "once", "doce", "trece", "catorce", "quince", "dieciséis", "diecisiete", "dieciocho", "diecinueve" };
static const char *const DECENAS[] = { "treinta", "cuarenta", "cincuenta", "sesenta", "setenta", "ochenta", "noventa" };
static const char *const CENTENAS[] = { "ciento", "doscientos", "trescientos", "cuatrocientos", "quinientos", "seiscientos", "setecientos", "ochocientos", "novecientos" };

// Agrega una palabra, separada por un espacio
static void agregar(String &s, const char *palabra) {
  if (s.length() && s[s.length() - 1] != ' ') s += ' ';
  s += palabra;
}

// Convierte de 1 a 999
static void grupo(String &s, int n) {
  if (n == 100) {
    agregar(s, "cien");
    return;
  }
  if (n > 100) {
    agregar(s, CENTENAS[n / 100 - 1]);
    n %= 100;
  }
  if (n >= 30) {
    agregar(s, DECENAS[n / 10 - 3]);
    n %= 10;
    if (n) agregar(s, "y");
  } else if (n > 20) {
    agregar(s, "veinti");
    s += UNIDADES[n - 21];
    return;
  } else if (n == 20) {
    agregar(s, "veinte");
    return;
  } else if (n >= 10) {
    agregar(s, DIECES[n - 10]);
    return;
  }
  if (n) agregar(s, UNIDADES[n - 1]);
}

// Convierte cualquier entero mayor que cero (recursivo para los millones)
static void cantidad(String &s, uint32_t n) {
  if (n >= 1000000) {
    uint32_t millones = n / 1000000;
    cantidad(s, millones);
    agregar(s, millones == 1 ? "millón" : "millónes");
    n %= 1000000;
  }
  if (n >= 1000) {
    if (n >= 2000) grupo(s, n / 1000);
    agregar(s, "mil");
    n %= 1000;
  }
  if (n) grupo(s, n);
}

// Agrega un entero sin signo en texto
static void enLetras(String &s, uint32_t n) {
  if (n == 0) {
    agregar(s, "cero");
    return;
  }
  cantidad(s, n);
  if (n % 10 == 1 && n % 100 != 11) s += 'o';  // un -> uno
}

static inline bool esDigito(char c) {
  return c >= '0' && c <= '9';
}

static inline bool empiezaNumero(const char *p) {
  return esDigito(p[0]) || (p[0] == '-' && esDigito(p[1]));
}

// Lee una tira de dígitos. Si es muy larga, la dice dígito por dígito
static const char *leerDigitos(String &s, const char *p) {
  const char *fin = p;
  while (esDigito(*fin)) fin++;

  if (fin - p > 9) {  // no entra con seguridad en 32 bits
    while (p < fin) enLetras(s, *p++ - '0');
  } else {
    while (*p == '0' && p + 1 < fin) {  // ceros a la izquierda
      agregar(s, "cero");
      p++;
    }
    enLetras(s, strtoul(p, NULL, 10));
  }
  return fin;
}

// Convierte [-]entero[.decimales][e[+-]exponente] y devuelve dónde termina
static const char *numeroALetras(String &s, const char *p) {
  if (*p == '-') {
    agregar(s, "menos");
    p++;
  }
  p = leerDigitos(s, p);

  if ((*p == '.' || *p == ',') && esDigito(p[1])) {
    agregar(s, "coma");
    p = leerDigitos(s, p + 1);
  }

  if (*p == 'e' || *p == 'E') {
    const char *q = p + 1;
    bool negativo = *q == '-';
    if (*q == '-' || *q == '+') q++;
    if (esDigito(*q)) {
      agregar(s, "por diez a la");
      if (negativo) agregar(s, "menos");
      p = leerDigitos(s, q);
    }
  }
  return p;
}

// Dice el texto en bloques, cortando en los espacios
void decirTexto(const char *s) {
  if (!out) return;
  static ESP8266SAM_ES sam;
  Serial.println(s);

  char trozo[MAX_TEXTO];
  size_t resto = strlen(s);
  while (resto) {
    size_t n = resto;
    if (n >= MAX_TEXTO) {
      n = MAX_TEXTO - 1;
      size_t corte = n;
      while (corte && s[corte] != ' ') corte--;
      if (corte) n = corte;
      else
        while (n > 1 && (s[n] & 0xC0) == 0x80) n--;  // no partir UTF-8
    }
    memcpy(trozo, s, n);
    trozo[n] = '\0';
    sam.Say(out, trozo);
    s += n;
    resto -= n;
    while (*s == ' ') {
      s++;
      resto--;
    }
  }
}

void decirTexto(const String &s) {
  decirTexto(s.c_str());
}

// Dice un número entero
void decirNumero(long val) {
  String s;
  s.reserve(160);
  uint32_t n = val;
  if (val < 0) {
    agregar(s, "menos");
    n = 0u - n;
  }
  enLetras(s, n);
  decirTexto(s);
}

void decirNumero(int num) {
  decirNumero((long)num);
}

// Dice un número en formato texto
void decirNumero(const char *p) {
  while (*p == ' ') p++;
  if (!empiezaNumero(p)) {  // texto vacío, nan, inf, etc.
    decirTexto("no es un número");
    return;
  }
  String s;
  s.reserve(160);
  numeroALetras(s, p);
  decirTexto(s);
}

void decirNumero(const String &num) {
  decirNumero(num.c_str());
}

void decirNumero(double num) {
  char buffer[24];
  snprintf(buffer, sizeof(buffer), "%.10g", num);
  decirNumero(buffer);
}

void decirNumero(float num) {
  char buffer[24];
  snprintf(buffer, sizeof(buffer), "%.7g", num);
  decirNumero(buffer);
}

// Convierte los números de una frase y la dice de una sola vez
void decirTextoYNumeros(const String &entrada) {
  String s;
  s.reserve(entrada.length() + 160);
  const char *p = entrada.c_str();

  while (*p) {
    if (empiezaNumero(p)) {
      p = numeroALetras(s, p);
      if (*p && !strchr(" .,;:!?)", *p)) s += ' ';  // "3euros" -> "trés euros"
    } else {
      s += *p++;
    }
  }
  decirTexto(s);
}
