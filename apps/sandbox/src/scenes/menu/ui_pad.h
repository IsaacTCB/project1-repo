#pragma once

#include "runtime/input_service.h"
struct UIPad {
    bool left, right, up, down;
    bool confirm, back;

    void update(const InputService &input) {
        this->left = input.is_key_just_pressed(Input::Key::Scancode::LEFT);
        this->right = input.is_key_just_pressed(Input::Key::Scancode::RIGHT);
        this->up = input.is_key_just_pressed(Input::Key::Scancode::UP);
        this->down = input.is_key_just_pressed(Input::Key::Scancode::DOWN);
        this->confirm = input.is_key_just_pressed(Input::Key::Scancode::RETURN);
        this->back = input.is_key_just_pressed(Input::Key::Scancode::ESCAPE);

        input.pad_foreach([&](auto device) -> void {
            if (input.is_pad_button_just_pressed(device, Input::Gamepad::Buttons::DPAD_LEFT)) {
                this->left = true;
            }
            if (input.is_pad_button_just_pressed(device, Input::Gamepad::Buttons::DPAD_RIGHT)) {
                this->right = true;
            }
            if (input.is_pad_button_just_pressed(device, Input::Gamepad::Buttons::DPAD_UP)) {
                this->up = true;
            }
            if (input.is_pad_button_just_pressed(device, Input::Gamepad::Buttons::DPAD_DOWN)) {
                this->down = true;
            }
            if (input.is_pad_button_just_pressed(device, Input::Gamepad::Buttons::SOUTH)) {
                this->confirm = true;
            }
            if (input.is_pad_button_just_pressed(device, Input::Gamepad::Buttons::EAST)) {
                this->back = true;
            }
        });
    }
};
