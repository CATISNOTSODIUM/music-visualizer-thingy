#include "raylib.h"
#include "utils.hpp"
#include <cassert>
#include <cmath>
#include <deque>
#include <filesystem>
#include <iostream>
#include <ostream>
#include <set>
#include <string>
#include <unistd.h>

static unsigned int stream_channels = 2;

struct music_buffer {
  music_buffer() : m_ring_buffer(MAX_BUFFER_SIZE) {}
  constexpr static size_t MAX_BUFFER_SIZE = 1 << 13;
  void load_from_buffer(void *buffer, unsigned int frames) {
    size_t offset = 0;
    if (m_offset.size() > 0 &&
        num_elements >= MAX_BUFFER_SIZE) { // kick the last loaded frame
      offset = m_offset.front();
      m_offset.pop_front();
      assert(offset <= num_elements);
      num_elements -= offset;
    }
    size_t incoming_elements = static_cast<size_t>(stream_channels) * frames;
    size_t copied_elements =
        std::min(MAX_BUFFER_SIZE - num_elements, incoming_elements);

    std::shift_left(m_ring_buffer.begin(), m_ring_buffer.end(), offset);
    std::memcpy(&m_ring_buffer.data()[num_elements], buffer,
                copied_elements * sizeof(buffer_t));
    num_elements += copied_elements;
    m_offset.push_back(copied_elements);
  }

  std::vector<buffer_t> m_ring_buffer;
  std::deque<size_t> m_offset;
  size_t num_elements = 0;
};

music_buffer global_buffer;

void callback(void *buffer, unsigned int frames) {
  global_buffer.load_from_buffer(buffer, frames);
}

int main(int argc, const char **argv) {
  if (argc <= 1) {
    LOG<"ERROR">() << "Missing file name" << std::endl;
    return 1;
  }

  size_t screen_width = 800;
  size_t screen_height = 450;
  InitWindow(screen_width, screen_height, "Audio player");
  SetTargetFPS(60);

  InitAudioDevice();
  SetAudioStreamBufferSizeDefault(1024);

  // decode once to a temp WAV: Music seeks in WAV are ~instant (MP3 rescans)
  const std::string cache =
      (std::filesystem::temp_directory_path() / "audio_cache.wav").string();
  Music music{};
  std::string cached_src; // file currently decoded into `cache`
  auto load_song = [&](const char *file_name) {
    if (IsMusicValid(music))
      UnloadMusicStream(music);
    if (cached_src != file_name) { // same file again -> reuse the WAV
      Wave w = LoadWave(file_name);
      WaveFormat(&w, w.sampleRate, 32, 2); // FFT expects float stereo
      ExportWave(w, cache.c_str());
      UnloadWave(w);
      cached_src = file_name;
    }
    music = LoadMusicStream(cache.c_str());
    AttachAudioStreamProcessor(music.stream, callback);
    PlayMusicStream(music);
  };
  load_song(argv[1]);
  constexpr float skip_time = 5.0f;
  std::set<float> checkpoints;
  bool apply_hanns = false;
  constexpr float quant_steps[] = {0.0f, 0.5f, 0.25f};
  int quant_idx = 0;
  std::string msg;
  float msg_alpha = 0.0f;
  auto flash = [&](std::string m) {
    msg = std::move(m);
    msg_alpha = 1.0f;
  };

  auto current_cp = [&]() {
    auto it = checkpoints.upper_bound(GetMusicTimePlayed(music) + 0.05f);
    return it == checkpoints.begin() ? checkpoints.end() : std::prev(it);
  };
  auto jump_to = [&](float t) {
    SeekMusicStream(music, t);
    flash(std::format("Checkpoint {:.2f}s", t));
  };

  while (!WindowShouldClose()) {
    UpdateMusicStream(music);
    if (IsFileDropped()) {
      FilePathList droppedFiles = LoadDroppedFiles();
      if (droppedFiles.count > 0) {
        load_song(droppedFiles.paths[0]);
      }
      UnloadDroppedFiles(droppedFiles);
    }

    if (IsKeyPressed(KEY_SPACE)) {
      if (IsMusicStreamPlaying(music)) {
        PauseMusicStream(music);
      } else {
        ResumeMusicStream(music);
        flash("Continue");
      }
    } else if (IsKeyPressed(KEY_D)) {
      SeekMusicStream(music, GetMusicTimePlayed(music) + skip_time);
    } else if (IsKeyPressed(KEY_A)) {
      SeekMusicStream(music, GetMusicTimePlayed(music) - skip_time);
    } else if (IsKeyPressed(KEY_S)) {
      float sampled = GetMusicTimePlayed(music);
      if (float q = quant_steps[quant_idx]; q > 0)
        sampled = std::round(sampled / q) * q;
      checkpoints.insert(sampled);
      flash(std::format("Checkpoint {:.2f}s", sampled));
    } else if (IsKeyPressed(KEY_X)) {
      float cur = GetMusicTimePlayed(music);
      auto it = std::upper_bound(checkpoints.begin(), checkpoints.end(), cur);
      float last_checkpoint =
          (it == checkpoints.begin()) ? 0.0f : *std::prev(it);
      SeekMusicStream(music, last_checkpoint);
      flash(std::format("Back to {:.2f}s", last_checkpoint));
    } else if (IsKeyPressed(KEY_E) && !checkpoints.empty()) {
      auto it = current_cp();
      it = (it == checkpoints.end()) ? checkpoints.begin() : std::next(it);
      if (it != checkpoints.end())
        jump_to(*it);
    } else if (IsKeyPressed(KEY_Q) && !checkpoints.empty()) {
      auto it = current_cp();
      if (it != checkpoints.end() && it != checkpoints.begin())
        jump_to(*std::prev(it));
    } else if (IsKeyPressed(KEY_W)) {
      auto it = current_cp();
      if (it != checkpoints.end()) {
        flash(std::format("Deleted {:.2f}s", *it));
        checkpoints.erase(it);
      }
    } else if (IsKeyPressed(KEY_R)) {
      quant_idx = (quant_idx + 1) % std::size(quant_steps);
      float q = quant_steps[quant_idx];
      flash(q > 0 ? std::format("Snap {}s", q) : "Snap off");
    } else if (IsKeyPressed(KEY_H)) {
      apply_hanns = !apply_hanns;
    }
    BeginDrawing();

    ClearBackground(RAYWHITE);

    DrawText(std::format("Time {}", GetMusicTimePlayed(music)).c_str(), 10, 10,
             10, LIGHTGRAY);
    DrawText(apply_hanns ? "Hann: ON" : "Hann: OFF", 10, 25, 10,
             apply_hanns ? DARKGREEN : GRAY);
    {
      float q = quant_steps[quant_idx];
      DrawText(q > 0 ? std::format("Snap: {}s", q).c_str() : "Snap: OFF", 80,
               25, 10, q > 0 ? DARKBLUE : GRAY);
    }
    DrawText("Checkpoints:", 10, 40, 10, GRAY);
    {
      int x = 10 + MeasureText("Checkpoints:", 10) + 6;
      auto cur = current_cp();
      for (auto it = checkpoints.begin(); it != checkpoints.end(); ++it) {
        std::string t = std::format("{:.2f}", *it);
        int w = MeasureText(t.c_str(), 10);
        if (it == cur) {
          DrawRectangle(x - 2, 38, w + 4, 13, GOLD);
          DrawText(t.c_str(), x, 40, 10, BLACK);
        } else {
          DrawText(t.c_str(), x, 40, 10, GRAY);
        }
        x += w + 8;
      }
    }
    if (msg_alpha > 0) {
      DrawText(msg.c_str(), 10, 60, 20, Fade(DARKGRAY, msg_alpha));
      msg_alpha -= GetFrameTime();
    }

    // left channel only
    float column_height = 1;
    std::vector<float> fft_buffer;
    handle_fft(global_buffer.m_ring_buffer, fft_buffer, stream_channels, 0,
               apply_hanns);
    float column_size = (float)screen_width / fft_buffer.size();
    for (size_t i = 0; i < fft_buffer.size(); ++i) {
      float my_column_height = column_height * fft_buffer[i];
      DrawRectangleV(
          {column_size * i, screen_height * 2.0f / 3.0f - my_column_height},
          {column_size, my_column_height},
          CLITERAL(Color){255, (uint8_t)(i * 255.0 / fft_buffer.size()), 0,
                          255});
    }

    const char *help = "SPC play  A/D -+5s  S mark  X back  Q/E prev/next  W "
                       "del  R snap  H hann";
    DrawText(help, 10, screen_height - 16, 10, LIGHTGRAY);

    EndDrawing();
  }
  UnloadMusicStream(music);
  std::filesystem::remove(cache);
  CloseAudioDevice();
  CloseWindow();
  return 0;
}