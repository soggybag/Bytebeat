#include "mcp4822.h"

#include <initializer_list>

#include "hardware/gpio.h"
#include "hardware/spi.h"
#include "pico/time.h"
#include "pins.h"

namespace mcp4822 {

namespace {

constexpr uint16_t kChanB = 1u << 15;
constexpr uint16_t kGain1x = 1u << 13;
constexpr uint16_t kActive = 1u << 12;

void send(uint16_t word) {
    gpio_put(pins::kDacCs, 0);
    spi_write16_blocking(spi0, &word, 1);
    gpio_put(pins::kDacCs, 1);  // the DAC loads its input register on this rising edge
}

}  // namespace

void init(unsigned baud_hz) {
    spi_init(spi0, baud_hz);
    spi_set_format(spi0, 16, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);  // mode 0,0 (datasheet 5.1)
    gpio_set_function(pins::kDacSck, GPIO_FUNC_SPI);
    gpio_set_function(pins::kDacSdi, GPIO_FUNC_SPI);
    for (unsigned p : {pins::kDacCs, pins::kDacLdac}) {
        gpio_init(p);
        gpio_put(p, 1);
        gpio_set_dir(p, GPIO_OUT);
    }
}

void write(uint16_t code_a, uint16_t code_b) {
    send(kGain1x | kActive | (code_a & 0x0FFF));
    send(kChanB | kGain1x | kActive | (code_b & 0x0FFF));
    gpio_put(pins::kDacLdac, 0);  // both outputs update together (LDAC low pulse >= 100 ns)
    busy_wait_at_least_cycles(40);
    gpio_put(pins::kDacLdac, 1);
}

void startStream() {
    // 12 MHz: ~CS falls half a clock before the first rising edge = 42 ns (the DAC wants 40).
    spi_set_baudrate(spi0, 12000000);
    gpio_set_function(pins::kDacCs, GPIO_FUNC_SPI);
}

void latch() {
    gpio_put(pins::kDacLdac, 0);  // low pulse >= 100 ns
    busy_wait_at_least_cycles(24);
    gpio_put(pins::kDacLdac, 1);
}

void latchAndQueue(uint16_t code_a, uint16_t code_b) {
    latch();
    spi_get_hw(spi0)->dr = kGain1x | kActive | (code_a & 0x0FFFu);
    spi_get_hw(spi0)->dr = kChanB | kGain1x | kActive | (code_b & 0x0FFFu);
}

void shutdown() {
    send(0);
    send(kChanB);
    gpio_put(pins::kDacLdac, 0);
    busy_wait_at_least_cycles(40);
    gpio_put(pins::kDacLdac, 1);
}

}  // namespace mcp4822
