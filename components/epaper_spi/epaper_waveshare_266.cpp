#include "epaper_waveshare.h"

namespace esphome::epaper_spi {

static const char *const TAG = "epaper_spi.waveshare_266";

bool EpaperWaveshare::initialise(bool partial) {
  EPaperBase::initialise(partial);
  if (partial) {
    this->cmd_data(0x32, this->partial_lut_, this->partial_lut_length_);
    this->cmd_data(0x3C, {0x80});
    this->cmd_data(0x22, {0xC0});
    this->command(0x20);
    this->next_delay_ = 100;
  } else {
    this->cmd_data(0x32, this->lut_, this->lut_length_);
    // Use Waveshare recommended border for full refresh
    this->cmd_data(0x3C, {0x01});
  }
  this->send_red_ = true;
  return true;
}

void EpaperWaveshare::set_window() {
  this->x_low_ &= ~7;
  this->x_high_ += 7;
  this->x_high_ &= ~7;
  uint16_t x_start = this->x_low_ / 8;
  uint16_t x_end = (this->x_high_ - 1) / 8;
  this->cmd_data(0x44, {(uint8_t) x_start, (uint8_t) (x_end)});
  this->cmd_data(0x4E, {(uint8_t) x_start});
  this->cmd_data(0x45, {(uint8_t) this->y_low_, (uint8_t) (this->y_low_ / 256), (uint8_t) (this->y_high_ - 1),
                        (uint8_t) ((this->y_high_ - 1) / 256)});
  this->cmd_data(0x4F, {(uint8_t) this->y_low_, (uint8_t) (this->y_low_ / 256)});
  ESP_LOGV(TAG, "Set window X: %u-%u, Y: %u-%u", this->x_low_, this->x_high_, this->y_low_, this->y_high_);
}

void EpaperWaveshare::refresh_screen(bool partial) {
  if (partial) {
    this->cmd_data(0x22, {0x0F});
  } else {
    // Ensure the RAM address/window is applied before a full refresh
    this->set_window();

    // Explicitly set RAM X/Y counters as some Waveshare panels expect them
    uint8_t x_start = (uint8_t)(this->x_low_ / 8);
    uint8_t y_low_l = (uint8_t)(this->y_low_ & 0xFF);
    uint8_t y_low_h = (uint8_t)((this->y_low_ >> 8) & 0xFF);
    this->cmd_data(0x4E, {x_start});
    this->cmd_data(0x4F, {y_low_l, y_low_h});

    // Write a zeroed "red" plane first (mirrors transfer_data behaviour)
    size_t row_length = (this->x_high_ - this->x_low_) / 8;
    FixedVector<uint8_t> zeros{};
    zeros.init(row_length);
    for (size_t i = 0; i < row_length; ++i)
      zeros[i] = 0x00;

    this->command(0x26);
    this->start_data_();
    for (uint16_t y = this->y_low_; y < this->y_high_; ++y) {
      this->write_array(&zeros.front(), row_length);
    }
    this->disable();

    // Now write the image buffer (black plane) using the internal buffer
    FixedVector<uint8_t> bytes_to_send{};
    bytes_to_send.init(row_length);

    this->command(0x24);
    this->start_data_();
    for (uint16_t y = this->y_low_; y < this->y_high_; ++y) {
      size_t data_idx = y * this->row_width_ + this->x_low_ / 8;
      for (size_t i = 0; i != row_length; i++) {
        bytes_to_send[i] = this->buffer_[data_idx++];
      }
      this->write_array(&bytes_to_send.front(), row_length);
    }
    this->disable();

    // Trigger waveform and display refresh
    this->cmd_data(0x22, {0xC7});
  }
  this->command(0x20);
  this->next_delay_ = partial ? 100 : 3000;
}

void EpaperWaveshare::deep_sleep() { this->cmd_data(0x10, {0x01}); }
}  // namespace esphome::epaper_spi
