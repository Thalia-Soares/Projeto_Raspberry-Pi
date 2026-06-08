#include <stdio.h>
#include <string.h>
#include <stdlib.h>

// Bibliotecas padrão do sistema e do Raspberry Pi Pico para controlar os pinos e o Wi-Fi
#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "hardware/adc.h"

// Bibliotecas para o protocolo MQTT (comunicação de rede) e controle da placa
#include "lwip/apps/mqtt.h"
#include "bsp/board.h"

/* --- Configurações de Conexão --- */
// Nome e a senha da rede Wi-Fi, e o IP do servidor (Broker) MQTT
#define SSID_WIFI "LIAH POCO"
#define SENHA_WIFI "Liah7"
#define IP_BROKER "34.243.217.54"

/* --- Tópicos do Projeto --- */
// Caminhos onde vou publicar a temperatura e ler os comandos do LED
#define TOP_TEMP "/thalia_soares/230024049/temperatura"
#define TOP_LED  "/thalia_soares/230024049/led"

/* --- Variáveis Globais --- */
mqtt_client_t *mqtt_client;          // Guarda as informações do cliente MQTT
volatile bool status_conexao = false; // Diz se estou conectada ou não no servidor
volatile int periodo_led = 0;         // Guarda o tempo que o LED deve piscar (recebido da internet)

absolute_time_t tempo_ultimo_toggle; // Guarda a hora exata em que o LED piscou por último
bool led_status = false;             // Guarda se o LED está aceso ou apagado

/* --- Configuração do Cliente MQTT --- */
// Estrutura com os dados de identificação que o servidor exige para nos conectar
struct mqtt_connect_client_info_t config_cliente = {
    "pico_w_client", 
    NULL, NULL, 
    60, 
    NULL, NULL, 0, 0
};

/* --- Função para ler a temperatura do RP2040 --- */
float ler_sensor_temp()
{
    // Seleciono o canal 4 do ADC, que é o sensor de temperatura interno da placa
    adc_select_input(4);
    uint16_t valor_bruto = adc_read();
    
    // Converto o valor binário do chip em tensão elétrica (Volts)
    const float fator_conversao = 3.3f / (1 << 12);
    float tensao = valor_bruto * fator_conversao;
    
    // Uso a fórmula matemática oficial da Raspberry Pi para transformar Volts em graus Celsius
    float resultado_temp = 27.0f - (tensao - 0.706f) / 0.001721f;
    return resultado_temp;
}

/* --- Callback: Status das requisições --- */
// Essa função roda automaticamente para me avisar na tela se o envio ou recebimento do MQTT deu certo
static void mqtt_status_cb(void *arg, err_t err)
{
    printf("MQTT Status: %d\n", err);
}

/* --- Callback: Recebimento de mensagens --- */
// Aqui é onde o código trata o que chega da internet para controlar o LED
static void mqtt_msg_cb(void *arg, const uint8_t *dados, uint16_t tam, uint8_t flags)
{
    char texto_recebido[64];
    memset(texto_recebido, 0, sizeof(texto_recebido));
    memcpy(texto_recebido, dados, tam); // Copio a mensagem recebida para o meu texto de forma segura

    printf("Payload recebido: %s\n", texto_recebido);

    // Tento converter o texto recebido em um número inteiro
    char *ponteiro_final;
    long valor_convertido = strtol(texto_recebido, &ponteiro_final, 10);

    // Se a mensagem for um número válido e maior que zero, atualizo o tempo do LED
    if (*ponteiro_final == '\0' && valor_convertido > 0)
    {
        periodo_led = valor_convertido;
        printf("Tempo do LED atualizado: %d s\n", periodo_led);
    }
    else
    {
        // Se enviarem zero ou algo inválido, o LED para de piscar e apaga na hora
        periodo_led = 0;
        cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 0);
        printf("LED desligado via comando\n");
    }
}

/* --- Callback: Identificação do tópico --- */
// Serve para mostrar no monitor serial em qual tópico a mensagem chegou
static void mqtt_topico_cb(void *arg, const char *topico, uint32_t tam)
{
    printf("Topico ativo: %s\n", topico);
}

/* --- Callback: Confirmação de conexão com o Broker --- */
// Roda quando o servidor aceita nossa conexão. Se der certo, ele já se inscreve no tópico do LED
static void mqtt_on_connect_cb(mqtt_client_t *client, void *arg, mqtt_connection_status_t status)
{
    if (status == MQTT_CONNECT_ACCEPTED)
    {
        printf("Conexao MQTT estabelecida!\n");
        status_conexao = true;

        // Me inscrevo no tópico do LED para ficar ouvindo os comandos que chegam
        mqtt_sub_unsub(client, TOP_LED, 0, mqtt_status_cb, NULL, 1);
        printf("Inscrito no topico: %s\n", TOP_LED);
    }
    else
    {
        printf("Erro na conexao MQTT: %d\n", status);
    }
}

/* --- Função para transmissão de dados --- */
// Pega o valor do sensor, transforma em texto e publica no tópico de temperatura
void transmitir_temperatura()
{
    float temp_atual = ler_sensor_temp();
    char msg_out[64];

    sprintf(msg_out, "%.2f", temp_atual); // Transforma o número quebrado (float) em texto
    printf("Enviando dados: %s para o broker\n", msg_out);

    // Envia o texto para o servidor MQTT
    mqtt_publish(mqtt_client, TOP_TEMP, msg_out, strlen(msg_out), 0, 0, mqtt_status_cb, NULL);
}

/* --- Loop Principal --- */
int main()
{
    // Inicializo a comunicação serial (USB) para ver as mensagens no computador
    stdio_init_all();
    sleep_ms(5000); // Espera 5 segundos para dar tempo de abrir o monitor serial

    // Tento ligar o chip de Wi-Fi da placa
    if (cyw43_arch_init())
    {
        printf("Falha ao iniciar módulo Wi-Fi\n");
        return -1;
    }

    // Configuro a placa como cliente (Station) e tento conectar no roteador
    cyw43_arch_enable_sta_mode();
    printf("Conectando ao ponto de acesso...\n");

    if (cyw43_arch_wifi_connect_timeout_ms(SSID_WIFI, SENHA_WIFI, CYW43_AUTH_WPA2_AES_PSK, 30000))
    {
        printf("Conexao Wi-Fi falhou!\n");
        return -1;
    }
    printf("Wi-Fi conectado com sucesso!\n");

    // Inicializo o conversor analógico-digital (ADC) e ligo o sensor de temperatura
    adc_init();
    adc_set_temp_sensor_enabled(true);

    // Traduzo o IP do texto do Broker para o formato de rede que a placa entende
    ip_addr_t broker_ip_addr;
    ip4addr_aton(IP_BROKER, &broker_ip_addr);

    // Crio uma nova instância do cliente MQTT e configuro as funções que vão tratar as mensagens
    mqtt_client = mqtt_client_new();
    mqtt_set_inpub_callback(mqtt_client, mqtt_topico_cb, mqtt_msg_cb, NULL);

    // Mando a placa tentar se conectar no servidor MQTT na porta padrão (1883)
    err_t status_con = mqtt_client_connect(mqtt_client, &broker_ip_addr, 1883, mqtt_on_connect_cb, NULL, &config_cliente);

    if (status_con != ERR_OK)
    {
        printf("Nao foi possivel iniciar a conexao MQTT\n");
        return -1;
    }

    // Variável para controlar quando o botão foi pressionado (borda de subida)
    bool estado_anterior_btn = false;

    // Loop que roda para sempre mantendo o sistema vivo
    while (true)
    {
        // Função obrigatória que mantém os pacotes de internet rodando em background
        cyw43_arch_poll();

        // Leio o estado atual do botão BOOTSEL da placa
        bool estado_atual_btn = board_button_read();

        // Se o botão foi apertado agora, mas antes estava solto, e a internet está ok, envia os dados
        if (estado_atual_btn && !estado_anterior_btn)
        {
            if (status_conexao)
            {
                transmitir_temperatura();
            }
        }
        estado_anterior_btn = estado_atual_btn; // Atualiza o estado do botão para a próxima volta do loop

        // Lógica de tempo para piscar o LED sem travar ou congelar o resto do programa
        if (periodo_led > 0)
        {
            // Se a diferença de tempo do último pisca até agora for maior ou igual ao tempo configurado:
            if (absolute_time_diff_us(tempo_ultimo_toggle, get_absolute_time()) >= (uint64_t)periodo_led * 1000000)
            {
                tempo_ultimo_toggle = get_absolute_time(); // Salva o tempo atual como o último pisca
                led_status = !led_status;                  // Inverte o estado (se estava ligado, desliga, e vice-versa)
                cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, led_status); // Aplica a mudança no LED físico
            }
        }

        sleep_ms(50); // Uma pequena pausa de 50 milissegundos para não sobrecarregar o processador
    }
}