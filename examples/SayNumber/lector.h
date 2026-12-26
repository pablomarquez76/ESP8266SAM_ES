#include <Arduino.h>
#include <ESP8266SAM_ES.h>
#include <AudioOutputInternalDAC.h>

AudioOutputInternalDAC *out = NULL;

static const size_t MAX_TEXTO = 60;  // incluye el '\0'

static const char *const UNIDADES[] = { "un", "dós", "trés", "cuatro", "cinco", "séis", "siete", "ocho", "nueve" };
static const char *const DIECES[] = { "diez", "once", "doce", "trece", "catorce", "quince", "dieciséis", "diecisiete", "dieciocho", "diecinueve" };
static const char *const DECENAS[] = { "treinta", "cuarenta", "cincuenta", "sesenta", "setenta", "ochenta", "noventa" };
static const char *const CENTENAS[] = { "ciento", "doscientos", "trescientos", "cuatrocientos", "quinientos", "seiscientos", "setecientos", "ochocientos", "novecientos" };

// Agrega una palabra, separada por un espacio
static void agregar(String &s, const char *palabra) {
  if (s.length()) s += ' ';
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

// Dice el texto en bloques, cortando en los espacios
void decirTexto(const String &s) {
  char texto[MAX_TEXTO];
  ESP8266SAM_ES sam;
  size_t inicio = 0, largo = s.length();
  Serial.println(s);
  while (inicio < largo) {
    size_t fin = largo;
    if (largo - inicio >= MAX_TEXTO) {
      int espacio = s.lastIndexOf(' ', inicio + MAX_TEXTO - 1);
      fin = espacio > (int)inicio ? espacio : inicio + MAX_TEXTO - 1;
    }
    s.substring(inicio, fin).toCharArray(texto, MAX_TEXTO);
    sam.Say(out, texto);
    inicio = fin;
    if (inicio < largo && s[inicio] == ' ') inicio++;
  }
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

// Dice un número en formato texto: [-]entero[.decimales][e[+-]exponente]
void decirNumero(const String &num) {
  const char *p = num.c_str();
  char *fin;
  String s;
  s.reserve(160);

  while (*p == ' ') p++;
  if (*p == '-') {
    agregar(s, "menos");  // conserva el signo en casos como -0.5
    p++;
  }
  if (!isDigit(*p)) {  // texto vacío, nan, inf, etc.
    decirTexto("no es un número");
    return;
  }
  enLetras(s, strtoul(p, &fin, 10));
  p = fin;

  if ((*p == '.' || *p == ',') && isDigit(p[1])) {
    agregar(s, "coma");
    p++;
    while (*p == '0' && isDigit(p[1])) {  // 3.05 -> "coma cero cinco"
      agregar(s, "cero");
      p++;
    }
    enLetras(s, strtoul(p, &fin, 10));
    p = fin;
  }

  if (*p == 'e' || *p == 'E') {
    long exponente = strtol(p + 1, NULL, 10);
    agregar(s, "por diez a la");
    if (exponente < 0) {
      agregar(s, "menos");
      exponente = -exponente;
    }
    enLetras(s, exponente);
  }
  decirTexto(s);
}

void decirNumero(int num) {
  decirNumero((long)num);
}

void decirNumero(double num) {
  char buffer[24];
  snprintf(buffer, sizeof(buffer), "%g", num);
  decirNumero(String(buffer));
}

void decirNumero(float num) {
  decirNumero((double)num);
}
