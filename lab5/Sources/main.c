#include "Cpu.h"
#include "Events.h"
#include "os_tasks.h"
#include "fsl_os_abstraction.h"

#include "FreeRTOS.h"
#include "semphr.h"
#include "ledrgb_hal.h"
#include <stdint.h>

#define MSG_QUEUE_LENGTH 5
#define MSG_QUEUE_MSG_SIZE sizeof(uint32_t)

/* Buffer de fila e handle global (já existia) */
static msg_queue_t msgqHandleBuffer;
msg_queue_handler_t msgqHandle;

/* Definição do mutex usado por os_tasks.c (antes era extern) */
SemaphoreHandle_t xLedMutex = NULL;

int main(void)
{
    /* Inicializa periféricos e RTOS (generated code) */
    PE_low_level_init();

    /* Inicializa driver do LED apenas uma vez */
    ledrgb_init();

    /* Cria mutex para proteger acesso ao LED (usado por os_tasks.c) */
    xLedMutex = xSemaphoreCreateMutex();
    if (xLedMutex == NULL) {
        /* falha ao criar mutex -> entrar em loop de erro */
        while (1) {
            ledrgb_setRedLed();
            OSA_TimeDelay(100);
            ledrgb_clearRedLed();
            OSA_TimeDelay(100);
        }
    }

    /* Cria fila (5 mensagens, cada de 4 bytes) */
    msgqHandle = OSA_MsgQCreate(&msgqHandleBuffer, MSG_QUEUE_LENGTH, MSG_QUEUE_MSG_SIZE);

    if (msgqHandle == (msg_queue_handler_t)0 || msgqHandle == (msg_queue_handler_t)-1) {
        /* Se falhar, piscar LED vermelho rápido para indicar erro */
        while (1) {
            ledrgb_setRedLed();
            OSA_TimeDelay(100);
            ledrgb_clearRedLed();
            OSA_TimeDelay(100);
        }
    }

    /* Inicia o RTOS (as tasks Task1 e Task2 são criadas pelo Processor Expert) */
    PEX_RTOS_START();

    /* Nunca chega aqui */
    for(;;);
}
