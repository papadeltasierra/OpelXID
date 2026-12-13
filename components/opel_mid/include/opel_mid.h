#pragma once

#include <stdint.h>
#include "esp_err.h"
#include "driver/gpio.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /* ── Display type ─────────────────────────────────────────────────────────── */

    /**
     * @brief Opel display variant.
     *
     * The 8-digit TID is fitted to the Astra F and Corsa B/Tigra.
     * The 10-digit TID/MID is fitted to the Astra G and Corsa C.
     */
    typedef enum
    {
        OPEL_MID_TYPE_TID_8 = 0,  /*!< 8-digit TID.  Slave address 0x4A.
                                        Frame: 2 symbol bytes + 8 data bytes. */
        OPEL_MID_TYPE_TID_10 = 1, /*!< 10-digit TID/MID.  Slave address 0x4D.
                                        Frame: 3 symbol bytes + 10 data bytes. */
    } opel_mid_type_t;

    /* ── Configuration ────────────────────────────────────────────────────────── */

    /**
     * @brief Device configuration passed to opel_mid_init().
     *
     * Each bus line has a separate, non-inverting, 3.3V-safe input GPIO and
     * an output GPIO driving a 2N2222 pull-down transistor.
     * OUT high pulls the bus low; OUT low releases it to the external pull-up.
     * All six GPIOs must be distinct. Clock stretching is unsupported.
     */
    typedef struct
    {
        gpio_num_t pin_sda_in;  /*!< SDA bus-level input                 */
        gpio_num_t pin_sda_out; /*!< SDA transistor drive                */
        gpio_num_t pin_scl_in;  /*!< SCL bus-level input                 */
        gpio_num_t pin_scl_out; /*!< SCL transistor drive                */
        gpio_num_t pin_mrq_in;  /*!< MRQ bus-level input                 */
        gpio_num_t pin_mrq_out; /*!< MRQ transistor drive                */
        opel_mid_type_t type; /*!< Display variant                       */
    } opel_mid_config_t;

/* ── Symbol flags ─────────────────────────────────────────────────────────── */

/** Radio Status byte (symbol byte 1) */
#define OPEL_MID_SYM_COMMA (1u << 6)      /*!< Comma symbol            */
#define OPEL_MID_SYM_RDS (1u << 5)        /*!< RDS symbol              */
#define OPEL_MID_SYM_TP (1u << 4)         /*!< TP symbol               */
#define OPEL_MID_SYM_STEREO (1u << 3)     /*!< Stereo symbol           */
#define OPEL_MID_SYM_AS (1u << 1)         /*!< AS symbol               */
#define OPEL_MID_SYM_TP_BRACKET (1u << 0) /*!< Bracket around TP       */

/** Tape Status byte (symbol byte 2) */
#define OPEL_MID_SYM_CD_IN (1u << 6)   /*!< CD-In symbol            */
#define OPEL_MID_SYM_DOLBY_C (1u << 5) /*!< Dolby C symbol          */
#define OPEL_MID_SYM_DOLBY_B (1u << 4) /*!< Dolby B symbol          */
#define OPEL_MID_SYM_CR (1u << 3)      /*!< CR symbol               */
#define OPEL_MID_SYM_CPS (1u << 2)     /*!< CPS symbol              */

/** CD Status byte (symbol byte 3 – 10-digit displays only) */
#define OPEL_MID_SYM_TRACK (1u << 5) /*!< Track symbol            */
#define OPEL_MID_SYM_RDM (1u << 4)   /*!< RDM symbol              */
#define OPEL_MID_SYM_PGM (1u << 3)   /*!< PGM symbol              */
#define OPEL_MID_SYM_DISC (1u << 2)  /*!< DISC symbol             */

    /**
     * @brief Symbol byte values for one display frame.
     *
     * Populate the relevant fields using the OPEL_MID_SYM_* flags above.
     * Parity bits (bit 0 of each byte) are computed automatically by the driver.
     * The @p cd field is ignored for 8-digit displays.
     */
    typedef struct
    {
        uint8_t radio; /*!< Radio status byte (byte 1) */
        uint8_t tape;  /*!< Tape  status byte (byte 2) */
        uint8_t cd;    /*!< CD    status byte (byte 3, 10-digit only) */
    } opel_mid_symbols_t;

    /* ── Handle ───────────────────────────────────────────────────────────────── */

    /** Opaque device handle returned by opel_mid_init(). */
    typedef struct opel_mid_dev_t *opel_mid_handle_t;

    /* ── API ──────────────────────────────────────────────────────────────────── */

    /**
     * @brief Initialise the library and configure GPIO pins.
     *
     * IN GPIOs remain inputs. OUT GPIOs are initialized low before enabling
     * their outputs, releasing all three bus lines to idle-high.
     *
     * @param[in]  config     Pointer to a populated configuration structure.
     * @param[out] out_handle Handle to pass to all other API functions.
     *
     * @return ESP_OK              on success.
     * @return ESP_ERR_INVALID_ARG if pointers are NULL, GPIOs are invalid,
     *                             or GPIO assignments overlap.
     * @return ESP_ERR_NO_MEM      if allocation fails.
     * @return other               propagated from GPIO configuration.
     */
    esp_err_t opel_mid_init(const opel_mid_config_t *config,
                            opel_mid_handle_t *out_handle);

    /**
     * @brief Release resources acquired by opel_mid_init().
     *
     * @param handle Handle obtained from opel_mid_init().
     *
     * @return ESP_OK              on success.
     * @return ESP_ERR_INVALID_ARG if @p handle is NULL.
     */
    esp_err_t opel_mid_deinit(opel_mid_handle_t handle);

    /**
     * @brief Send the power-on test sequence.
     *
     * Must be called once after the AA (Antenna Amplifier / radio-on) signal
     * is asserted and before the first opel_mid_send().
     * Timing requirements (from §Power on Test):
     *   T1 (SCL pulse)  100–500 ms
     *   T2 (MRQ pulse)  500 µs – 1 ms
     *   T3 (gap to data) 1–2 ms
     *
     * @param handle Handle obtained from opel_mid_init().
     *
     * @return ESP_OK              on success.
     * @return ESP_ERR_INVALID_ARG if @p handle is NULL.
     */
    esp_err_t opel_mid_power_on(opel_mid_handle_t handle);

    /**
     * @brief Send a text frame to the display.
     *
     * The bus protocol follows the modified I2C scheme documented at
     * https://wiki.carluccio.de/index.php/Opel_TID :
     *   – 3-wire bus: SDA, SCL, MRQ
     *   – MSB-first, 7 data bits + 1 odd parity bit per byte
     *   – Per-byte ACK; up to 3 retries on parity error before aborting
     *
     * @p text is space-padded to the display width if shorter; characters
     * beyond the display width are silently truncated.
     *
     * @param handle  Handle obtained from opel_mid_init().
     * @param text    Null-terminated ASCII string.  Must not be NULL.
     * @param symbols Symbol flags, or NULL to clear all symbols.
     *
     * @return ESP_OK              on success.
     * @return ESP_ERR_INVALID_ARG if @p handle or @p text is NULL.
     * @return ESP_ERR_TIMEOUT     if the slave does not respond.
     */
    esp_err_t opel_mid_send(opel_mid_handle_t handle,
                            const char *text,
                            const opel_mid_symbols_t *symbols);

    /**
     * @brief Send a raw data frame to the display (10-digit only).
     *
     * Allows direct transmission of pre-formatted data frames for
     * specialized use cases. The frame must be 11 bytes total:
     *   Byte 0:     Slave address (0x4D for 10-digit)
     *   Bytes 1-3:  3 symbol bytes
     *   Bytes 4-13: 10 data bytes (ASCII or other encoded values)
     *
     * The bus protocol follows the modified I2C scheme documented at
     * https://wiki.carluccio.de/index.php/Opel_TID :
     *   – 3-wire bus: SDA, SCL, MRQ
     *   – MSB-first, 7 data bits + 1 odd parity bit per byte
     *   – Per-byte ACK; up to 3 retries on parity error before aborting
     *
     * @param handle Handle obtained from opel_mid_init().
     * @param data   Pointer to raw frame data (11 bytes).
     *
     * @return ESP_OK              on success.
     * @return ESP_ERR_INVALID_ARG if @p handle or @p data is NULL.
     * @return ESP_ERR_TIMEOUT     if the slave does not respond.
     */
    esp_err_t opel_mid10_send(opel_mid_handle_t handle,
                              const uint8_t *data);

    /**
     * @brief Send a clock/time update from a packed five-byte payload.
     *
     * Decodes the packed clock-time payload used by Zafira and encodes an eight-byte
     * display frame. UTC and the signed local offset are transmitted separately.
     *
     * Input fields are packed MSB first, not raw RDS block bytes:
     *   Byte 0: [MJD bits 16-9(8)]
     *   Byte 1: [MJD bits 8-1(8)]
     *   Byte 2: [MJD bit 0(1) | UTC hour(5) | UTC minute bits 5-4(2)]
     *   Byte 3: [UTC minute bits 3-0(4) | offset sign(1) | magnitude bits 4-2(3)]
     *   Byte 4: [magnitude bits 1-0(2) | padding(6)]
     * Senders must zero the padding bits; the decoder ignores them.
     * Offset magnitude is in half-hours (0-31); sign 1 means west/negative.
     * Seconds are not represented.
     *
     * @param handle         Handle obtained from opel_mid_init().
     * @param rds_time_block Pointer to at least five bytes in the layout above.
     *                       The former four-byte layout is no longer supported.
     *
     * @return ESP_OK              on success.
     * @return ESP_ERR_INVALID_ARG if handle or rds_time_block is NULL,
     *                            or UTC hour/minute is out of range.
     * @return ESP_ERR_TIMEOUT     if the slave does not respond.
     */
    esp_err_t opel_mid_set_time(opel_mid_handle_t handle,
                                const uint8_t *rds_time_block);

#ifdef __cplusplus
}
#endif
