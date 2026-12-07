 /*
 Teclas:
  - Digite o codigo da pessoa e pressione # para confirmar.
  - '*' para apagar a digitacao.
  - Monitor Serial:
      R = ranking de permanencia
      H = relatorio por horario
      P = mostrar pessoas cadastradas
      L = historico de acessos
*/

#include <Wire.h>
#include <RTClib.h>
#include <Keypad.h>

// CONFIGURACAO DO HARDWARE 

const byte LINHAS = 4;
const byte COLUNAS = 4;

char teclas[LINHAS][COLUNAS] = {
  {'1', '2', '3', 'A'},
  {'4', '5', '6', 'B'},
  {'7', '8', '9', 'C'},
  {'*', '0', '#', 'D'}
};

byte pinosLinhas[LINHAS] = {2, 3, 4, 5};
byte pinosColunas[COLUNAS] = {A0, A1, A2, A3};

Keypad teclado = Keypad(makeKeymap(teclas), pinosLinhas, pinosColunas,LINHAS, COLUNAS);
RTC_DS3231 relogio;

const int LED_VERDE = 6;
const int LED_VERMELHO = 7;
const int BUZZER = 8;

// CONSTANTES DO SISTEMA 

const int MAX_PESSOAS = 10;
const int MAX_REGISTROS = 50;

enum Periodo {
  MANHA = 0,
  TARDE = 1,
  NOITE = 2
};

// CLASSE PESSOA 

class Pessoa {
private:
  int id;
  String nome;
  String codigo;
  bool estaDentro;
  uint32_t horarioEntrada;
  uint32_t tempoTotal;
  int quantidadeEntradas;
  int entradasPorPeriodo[3];

public:
  Pessoa() {
    id = 0;
    nome = "";
    codigo = "";
    estaDentro = false;
    horarioEntrada = 0;
    tempoTotal = 0;
    quantidadeEntradas = 0;

    for (int i = 0; i < 3; i++) {
      entradasPorPeriodo[i] = 0;
    }
  }

  void cadastrar(int novoId, String novoNome, String novoCodigo) {
    id = novoId;
    nome = novoNome;
    codigo = novoCodigo;
  }

  bool conferirCodigo(String tentativa) {
    return codigo == tentativa;
  }

  void registrarEntrada(DateTime agora) {
    estaDentro = true;
    horarioEntrada = agora.unixtime();
    quantidadeEntradas++;

    int hora = agora.hour();

    if (hora >= 6 && hora < 12) {
      entradasPorPeriodo[MANHA]++;
    } else if (hora >= 12 && hora < 18) {
      entradasPorPeriodo[TARDE]++;
    } else {
      entradasPorPeriodo[NOITE]++;
    }
  }

  uint32_t registrarSaida(DateTime agora) {
    uint32_t duracao = agora.unixtime() - horarioEntrada;
    tempoTotal += duracao;
    estaDentro = false;
    horarioEntrada = 0;
    return duracao;
  }


  int getId() {
    return id;
  }
  String getNome() {
    return nome;
  }
  bool getEstaDentro() {
    return estaDentro;
  }
  uint32_t getTempoTotal() {
    return tempoTotal;
  }
  int getQuantidadeEntradas() {
    return quantidadeEntradas;
  }
  int getEntradasPeriodo(int periodo) {
    return entradasPorPeriodo[periodo];
  }
};

// ESTRUTURA DE REGISTRO

struct Registro {
  String nomePessoa;
  String tipoEvento;
  DateTime horario;
  uint32_t duracao;
};

 // CLASSE SISTEMA DE ACESSO 

class SistemaAcesso {
private:
  Pessoa pessoas[MAX_PESSOAS];
  Registro historico[MAX_REGISTROS];

  int totalPessoas;
  int totalRegistros;

  int procurarPessoa(String codigo) {
    for (int i = 0; i < totalPessoas; i++) {
      if (pessoas[i].conferirCodigo(codigo)) {
        return i;
      }
    }
    return -1;
  }

  void adicionarRegistro(String nome, String evento, DateTime horario, uint32_t duracao) {
    if (totalRegistros < MAX_REGISTROS) {
      historico[totalRegistros].nomePessoa = nome;
      historico[totalRegistros].tipoEvento = evento;
      historico[totalRegistros].horario = horario;
      historico[totalRegistros].duracao = duracao;
      totalRegistros++;
    } else {
      Serial.println("Aviso: historico cheio. Registro nao armazenado.");
    }
  }

  void imprimirDuracao(uint32_t segundos) {
    uint32_t horas = segundos / 3600;
    uint32_t minutos = (segundos % 3600) / 60;
    uint32_t resto = segundos % 60;

    Serial.print(horas);
    Serial.print("h ");
    Serial.print(minutos);
    Serial.print("min ");
    Serial.print(resto);
    Serial.print("s");
  }

public:
  SistemaAcesso() {
    totalPessoas = 0;
    totalRegistros = 0;
  }

  bool registrarPessoa(int id, String nome, String codigo) {
    if (totalPessoas >= MAX_PESSOAS) {
      Serial.println("Limite de pessoas atingido.");
      return false;
    }

    if (procurarPessoa(codigo) != -1) {
      Serial.println("Esse codigo ja esta cadastrado.");
      return false;
    }

    pessoas[totalPessoas].cadastrar(id, nome, codigo);
    totalPessoas++;

    Serial.print("Pessoa cadastrada: ");
    Serial.println(nome);
    return true;
  }

  bool processarAcesso(String codigo, DateTime agora) {
    int indice = procurarPessoa(codigo);

    if (indice == -1) {
      Serial.println("ACESSO NEGADO: codigo nao cadastrado.");
      return false;
    }
    if (!pessoas[indice].getEstaDentro()) {
      if (agora.hour() < 6 || agora.hour() >= 22) {
        Serial.println("ACESSO NEGADO: fora do horario permitido.");
        return false;
      }

      pessoas[indice].registrarEntrada(agora);

      adicionarRegistro(pessoas[indice].getNome(), "ENTRADA", agora, 0);

      Serial.print("ENTRADA AUTORIZADA: ");
      Serial.println(pessoas[indice].getNome());
      return true;
    } else {

      uint32_t duracao = pessoas[indice].registrarSaida(agora);

      adicionarRegistro(pessoas[indice].getNome(), "SAIDA", agora, duracao);

      Serial.print("SAIDA REGISTRADA: ");
      Serial.println(pessoas[indice].getNome());

      Serial.print("Permanencia nesta visita: ");
      imprimirDuracao(duracao);
      Serial.println();
      return true;
    }
  }

  void mostrarPessoas() {
    Serial.println("\n--- PESSOAS CADASTRADAS ---");

    for (int i = 0; i < totalPessoas; i++) {
      Serial.print("ID: ");
      Serial.print(pessoas[i].getId());
      Serial.print(" | Nome: ");
      Serial.print(pessoas[i].getNome());
      Serial.print(" | Situacao: ");

      if (pessoas[i].getEstaDentro()) {
        Serial.println("DENTRO");
      } else {
        Serial.println("FORA");
      }
    }
  }

  void mostrarRanking() {
    Serial.println("\n--- RANKING DE PERMANENCIA ---");

    Pessoa ordenadas[MAX_PESSOAS];

    for (int i = 0; i < totalPessoas; i++) {
      ordenadas[i] = pessoas[i];
    }

    for (int i = 0; i < totalPessoas - 1; i++) {
      for (int j = 0; j < totalPessoas - 1 - i; j++) {
        if (ordenadas[j].getTempoTotal() <
            ordenadas[j + 1].getTempoTotal()) {

          Pessoa auxiliar = ordenadas[j];
          ordenadas[j] = ordenadas[j + 1];
          ordenadas[j + 1] = auxiliar;
        }
      }
    }

    for (int i = 0; i < totalPessoas; i++) {
      Serial.print(i + 1);
      Serial.print("o - ");
      Serial.print(ordenadas[i].getNome());
      Serial.print(" | Permanencia: ");
      imprimirDuracao(ordenadas[i].getTempoTotal());
      Serial.print(" | Entradas: ");
      Serial.println(ordenadas[i].getQuantidadeEntradas());
    }
  }

  void mostrarRelatorioHorarios() {
    Serial.println("\n--- RELATORIO DE HORARIOS ---");

    for (int i = 0; i < totalPessoas; i++) {
      Serial.println(pessoas[i].getNome());

      Serial.print("Manha (06h-11h59): ");
      Serial.println(pessoas[i].getEntradasPeriodo(MANHA));

      Serial.print("Tarde (12h-17h59): ");
      Serial.println(pessoas[i].getEntradasPeriodo(TARDE));

      Serial.print("Noite (18h-23h59): ");
      Serial.println(pessoas[i].getEntradasPeriodo(NOITE));

      Serial.println("-------------------------");
    }
  }

  void mostrarHistorico() {
    Serial.println("\n--- HISTORICO DE ACESSOS ---");

    for (int i = 0; i < totalRegistros; i++) {
      Serial.print(historico[i].nomePessoa);
      Serial.print(" | ");
      Serial.print(historico[i].tipoEvento);
      Serial.print(" | ");

      DateTime data = historico[i].horario;

      if (data.hour() < 10) Serial.print("0");
      Serial.print(data.hour());
      Serial.print(":");
      if (data.minute() < 10) Serial.print("0");
      Serial.print(data.minute());
      Serial.print(":");
      if (data.second() < 10) Serial.print("0");
      Serial.println(data.second());

      if (historico[i].tipoEvento == "SAIDA") {
        Serial.print("Permanencia: ");
        imprimirDuracao(historico[i].duracao);
        Serial.println();
      }
    }
  }
};

SistemaAcesso sistema;
String codigoDigitado = "";

void sinalizarAcesso(bool autorizado) {
  if (autorizado) {
    digitalWrite(LED_VERDE, HIGH);
    digitalWrite(LED_VERMELHO, LOW);
    tone(BUZZER, 1200, 150);

    delay(2500);

    digitalWrite(LED_VERDE, LOW);
  } else {
    digitalWrite(LED_VERMELHO, HIGH);
    digitalWrite(LED_VERDE, LOW);
    tone(BUZZER, 300, 500);
    delay(600);
    digitalWrite(LED_VERMELHO, LOW);
  }
}

void imprimirMenuSerial() {
  Serial.println("\n===== SISTEMA DE CONTROLE DE ACESSO =====");
  Serial.println("Digite no teclado o codigo e pressione #.");
  Serial.println("* apaga a digitacao.");
  Serial.println("No Monitor Serial, digite:");
  Serial.println("R - Ranking de permanencia");
  Serial.println("H - Relatorio por horarios");
  Serial.println("P - Pessoas cadastradas");
  Serial.println("L - Historico de acessos");
  Serial.println("=========================================");
}
// SETUP E LOOP

void setup() {
  Serial.begin(9600);

  pinMode(LED_VERDE, OUTPUT);
  pinMode(LED_VERMELHO, OUTPUT);
  pinMode(BUZZER, OUTPUT);

  if (!relogio.begin()) {
    Serial.println("ERRO: modulo RTC DS3231 nao encontrado.");
    while (true) {
      digitalWrite(LED_VERMELHO, HIGH);
      delay(300);
      digitalWrite(LED_VERMELHO, LOW);
      delay(300);
    }
  }


  if (relogio.lostPower()) {
    relogio.adjust(DateTime(F(__DATE__), F(__TIME__)));
  }
}

void loop() {
  char tecla = teclado.getKey();

  if (tecla) {
    if (tecla >= '0' && tecla <= '9') {
      if (codigoDigitado.length() < 8) {
        codigoDigitado += tecla;
        Serial.print("*");
      }
    }

    else if (tecla == '*') {
      codigoDigitado = "";
      Serial.println("\nDigitacao apagada.");
    }

    else if (tecla == '#') {
      Serial.println();

      if (codigoDigitado.length() > 0) {
        DateTime agora = relogio.now();

        bool autorizado = sistema.processarAcesso(codigoDigitado, agora);
        sinalizarAcesso(autorizado);
      } else {
        Serial.println("Digite um codigo antes de confirmar.");
      }

      codigoDigitado = "";
    }
  }

  if (Serial.available()) {
    char comando = Serial.read();

    if (comando == 'R' || comando == 'r') {
      sistema.mostrarRanking();
    } else if (comando == 'H' || comando == 'h') {
      sistema.mostrarRelatorioHorarios();
    } else if (comando == 'P' || comando == 'p') {
      sistema.mostrarPessoas();
    } else if (comando == 'L' || comando == 'l') {
      sistema.mostrarHistorico();
    }
  }
}
