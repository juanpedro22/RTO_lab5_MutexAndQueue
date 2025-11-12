#include "Cpu.h"
#include "Events.h"
#include "os_tasks.h"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include "fsl_os_abstraction.h"
#include "ledrgb_hal.h"

#ifndef pdMS_TO_TICKS
#define pdMS_TO_TICKS(ms) ((TickType_t)(((TickType_t)(ms) * (TickType_t)configTICK_RATE_HZ) / 1000U))
#endif

/* Estrutura da mensagem */
typedef struct {
    uint32_t seq;
} demo_msg_t;

/* Fila compartilhada (deve ser criada/instanciada em outro módulo, ex: main.c) */
extern msg_queue_handler_t msgqHandle;

/* Mutex para proteger acesso ao hardware do LED (criar em main.c com xSemaphoreCreateMutex()) */
extern SemaphoreHandle_t xLedMutex;

/* ---------------- Task1 (Producer) ---------------- */
void Task1_task(os_task_param_t task_init_data)
{
    typedef enum { STATE_RED_ON, STATE_RED_OFF } fsm1_state_t;
    fsm1_state_t currentState = STATE_RED_ON;

    /* NOTE: ledrgb_init() deve ser chamado uma vez (por exemplo em main()) antes do scheduler iniciar.
       Removido das tasks para evitar reinicializações acidentais do driver. */

    demo_msg_t msg;
    static uint32_t seq = 0;

#ifdef PEX_USE_RTOS
    while (1) {
#endif
        switch (currentState) {
            case STATE_RED_ON:
                /* Garantir que GREEN está desligado antes de ligar RED (evita "laranja") */
                if (xLedMutex != NULL) {
                    if (xSemaphoreTake(xLedMutex, portMAX_DELAY) == pdTRUE) {
                        ledrgb_clearGreenLed();
                        ledrgb_setRedLed();
                        xSemaphoreGive(xLedMutex);
                    }
                } else {
                    /* Se mutex não estiver disponível, faça de forma conservadora */
                    ledrgb_clearGreenLed();
                    ledrgb_setRedLed();
                }

                /* Manter RED ligado por 500 ms */
                vTaskDelay(pdMS_TO_TICKS(500));

                /* Desligar RED antes de postar a mensagem */
                if (xLedMutex != NULL) {
                    if (xSemaphoreTake(xLedMutex, portMAX_DELAY) == pdTRUE) {
                        ledrgb_clearRedLed();
                        xSemaphoreGive(xLedMutex);
                    }
                } else {
                    ledrgb_clearRedLed();
                }

                /* Pequena cedência cooperativa — opcional */
                taskYIELD();

                /* Postar a mensagem na fila.
                   A implementação de OSA_MsgQPut deve copiar o conteúdo da mensagem.
                   Se a fila armazenar ponteiros, troque para msg estático ou ajuste conforme API. */
                msg.seq = seq++;
                OSA_MsgQPut(msgqHandle, (void *)&msg);

                /* Espaçamento: estado OFF */
                currentState = STATE_RED_OFF;
                break;

            case STATE_RED_OFF:
                /* Espera com RED desligado por 500 ms */
                vTaskDelay(pdMS_TO_TICKS(500));
                currentState = STATE_RED_ON;
                break;

            default:
                currentState = STATE_RED_ON;
                break;
        }
#ifdef PEX_USE_RTOS
    }
#endif
}

/* ---------------- Task2 (Consumer) ---------------- */
void Task2_task(os_task_param_t task_init_data)
{
    typedef enum { STATE_GREEN_ON, STATE_GREEN_OFF } fsm2_state_t;
    fsm2_state_t currentState = STATE_GREEN_ON;

    /* NOTE: ledrgb_init() removido daqui. Inicialize o driver uma vez em main(). */

    demo_msg_t rx;
    osa_status_t status;

#ifdef PEX_USE_RTOS
    while (1) {
#endif
        /* Bloqueia até uma mensagem chegar */
        status = OSA_MsgQGet(msgqHandle, (void *)&rx, OSA_WAIT_FOREVER);
        if (status == kStatus_OSA_Success) {
            /* Antes de acionar GREEN, garantir que RED está desligado (evita overlap) e proteger operação com mutex */
            if (xLedMutex != NULL) {
                if (xSemaphoreTake(xLedMutex, portMAX_DELAY) == pdTRUE) {
                    /* Operação atômica: limpar RED e ligar GREEN */
                    ledrgb_clearRedLed();

                    /* Run one green cycle per message received */
                    switch (currentState) {
                        case STATE_GREEN_ON:
                            ledrgb_setGreenLed();
                            vTaskDelay(pdMS_TO_TICKS(300));
                            currentState = STATE_GREEN_OFF;
                            break;

                        case STATE_GREEN_OFF:
                            ledrgb_clearGreenLed();
                            vTaskDelay(pdMS_TO_TICKS(300));
                            currentState = STATE_GREEN_ON;
                            break;

                        default:
                            currentState = STATE_GREEN_ON;
                            break;
                    }

                    xSemaphoreGive(xLedMutex);
                }
            } else {
                /* Sem mutex: executar de forma conservadora */
                ledrgb_clearRedLed();

                switch (currentState) {
                    case STATE_GREEN_ON:
                        ledrgb_setGreenLed();
                        vTaskDelay(pdMS_TO_TICKS(300));
                        currentState = STATE_GREEN_OFF;
                        break;

                    case STATE_GREEN_OFF:
                        ledrgb_clearGreenLed();
                        vTaskDelay(pdMS_TO_TICKS(300));
                        currentState = STATE_GREEN_ON;
                        break;

                    default:
                        currentState = STATE_GREEN_ON;
                        break;
                }
            }
        }
#ifdef PEX_USE_RTOS
    }
#endif
}
