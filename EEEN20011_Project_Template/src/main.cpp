
#include "mbed.h"
#include "potentiometer.cpp"
#include "C12832.h"

class SamplingPotentiometer : public Potentiometer {
private:
    float samplingFrequency, samplingPeriod;
    Ticker sampler;

public:
    SamplingPotentiometer(PinName p, float v, float fs);
};

SamplingPotentiometer::SamplingPotentiometer(PinName p, float v, float fs)
    : Potentiometer(p, v),
      samplingFrequency(fs),
      samplingPeriod(1.0f / fs)
{
    sampler.attach(
        callback(this, &Potentiometer::sample),
        std::chrono::microseconds((int)(samplingPeriod * 1000000))
    );
}

DigitalOut LD2(D13);
DigitalOut led_red(D5);
DigitalOut led_blue(D8);
DigitalOut led_green(D9);

typedef enum {
    home, state2, state3, history_loading, history_set, no_history, new_alarm, countdown, pause, timer_finished
} ProgramState;

ProgramState state = home;

C12832 lcd(D11, D13, D12, D7, D10);

DigitalIn fire(D4);
AnalogIn up(A2);
AnalogIn down(A3);
AnalogIn left(A4);
AnalogIn right(A5);

bool previousset = false;
int previous_timer = 0;

int main()
{
    SamplingPotentiometer pot1(A0, 3.3f, 200.0f);
    SamplingPotentiometer pot2(A1, 3.3f, 200.0f);

    int minutes = 0;
    int seconds = 0;

    Timer countdown_timer;
    Timer history_load_timer;

    bool countdown_started = false;
    bool fire_pressed_prev = false;
    bool fire_pressed_current = false;

    bool down_pressed_prev = false;

    int countdown_duration = 0;
    int remaining = 0;

    int displayed_minutes = -1;
    int displayed_seconds = -1;
    int displayed_remaining = -1;

    bool new_alarm_drawn = false;

    ProgramState last_state = state;

    lcd.cls();

    while (1) {

        if (state == no_history) {
            led_blue = 0;
        }

        fire_pressed_current = (fire == 1 && !fire_pressed_prev);
        fire_pressed_prev = (fire == 1);

        bool upPressed = (up.read() > 0.1f);

        bool downNow = (down.read() > 0.1f);
        bool downPressed = (downNow && !down_pressed_prev);
        down_pressed_prev = downNow;

        if (state != last_state) {
            lcd.cls();

            if (state == new_alarm) {
                new_alarm_drawn = false;
                displayed_minutes = -1;
                displayed_seconds = -1;
            }

            if (state == countdown) {
                displayed_remaining = -1;
            }

            last_state = state;
        }

        switch (state) {

            case home:
                led_blue = 1;
                led_green = 1;
                led_red = 0;

                lcd.line(40, 3, 40, 16, 1);
                lcd.line(34, 9, 40, 3, 1);
                lcd.line(46, 9, 40, 3, 1);

                lcd.line(110, 3, 110, 16, 1);
                lcd.line(104, 10, 110, 16, 1);
                lcd.line(116, 10, 110, 16, 1);

                lcd.locate(20, 20);
                lcd.printf("New Alarm");

                lcd.locate(89, 20);
                lcd.printf("History");

                if (fire_pressed_current) {
                    state = state2;
                }
                else if (downPressed) {
                    if (previousset) {
                        history_load_timer.reset();
                        history_load_timer.start();
                        state = history_loading;
                    }
                    else {
                        state = no_history;
                    }
                }
                else if (upPressed) {
                    state = new_alarm;
                }

                break;

            case state2:
                break;

            case no_history:
                
                lcd.locate(35, 5);
                lcd.printf("NO HISTORY");

                lcd.line(50, 16, 50, 26, 1);
                lcd.line(45, 21, 50, 26, 1);
                lcd.line(55, 21, 50, 26, 1);

                lcd.locate(60, 19);
                lcd.printf("Return");
                if (downPressed) {
                    state = home;
                }

            break;

            case new_alarm: {

                float pot1Value = pot1.getCurrentSampleNorm();
                float pot2Value = pot2.getCurrentSampleNorm();

                minutes = (int)(pot1Value * 10);
                seconds = (int)(pot2Value * 60);

                if (minutes > 9) minutes = 9;
                if (seconds > 59) seconds = 59;

                if (!new_alarm_drawn) {

                    lcd.line(7, 18, 7, 28, 1);
                    lcd.line(1, 22, 7, 28, 1);
                    lcd.line(13, 22, 7, 28, 1);

                    lcd.locate(12, 21);
                    lcd.printf("Return");

                    lcd.line(66, 18, 78, 30, 1);
                    lcd.line(78, 18, 66, 30, 1);

                    lcd.locate(80, 21);
                    lcd.printf("Start alarm");

                    new_alarm_drawn = true;
                }

                if (minutes != displayed_minutes ||
                    seconds != displayed_seconds) {

                    lcd.fillrect(0, 0, 60, 10, 0);
                    lcd.locate(0, 0);
                    lcd.printf("Minutes: %d", minutes);

                    lcd.fillrect(0, 12, 55, 15, 0);
                    int minuteBar = (minutes * 55) / 9;
                    lcd.fillrect(0, 12, minuteBar, 15, 1);

                    lcd.fillrect(64, 0, 127, 10, 0);
                    lcd.locate(64, 0);
                    lcd.printf("Seconds: %d", seconds);

                    lcd.fillrect(64, 12, 119, 15, 0);
                    int secondBar = (seconds * 55) / 59;
                    lcd.fillrect(64, 12,
                        64 + secondBar, 15, 1);

                    displayed_minutes = minutes;
                    displayed_seconds = seconds;
                }

                if (fire_pressed_current) {
                    previous_timer = (minutes * 60) + seconds;
                    previousset = true;

                    countdown_started = false;
                    state = countdown;
                }
                else if (downPressed) {
                    state = home;
                }

                break;
            }

            case history_loading: {

                int elapsed =
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                        history_load_timer.elapsed_time()
                    ).count();

                int dots = (elapsed / 250) % 4;

                lcd.fillrect(20, 8, 110, 20, 0);
                lcd.locate(35, 10);
                lcd.printf("Loading");

                for (int i = 0; i < dots; i++) {
                    lcd.printf(".");
                }

                if (elapsed >= 1200) {
                    history_load_timer.stop();
                    state = history_set;
                }

                break;
            }

            case history_set:

                lcd.locate(3, 3);
                lcd.printf("Run for %dm and %ds",
                    previous_timer / 60,
                    previous_timer % 60);

                lcd.line(12, 17, 12, 26, 1);
                lcd.line(7, 22, 12, 27, 1);
                lcd.line(17, 22, 12, 27, 1);

                lcd.locate(20, 20);
                lcd.printf("Return");

                lcd.line(77, 17, 89, 29, 1);
                lcd.line(89, 17, 77, 29, 1);

                lcd.locate(92, 20);
                lcd.printf("Rerun");

                if (downPressed) {
                    state = home;
                }
                else if (fire_pressed_current) {
                    minutes = previous_timer / 60;
                    seconds = previous_timer % 60;

                    countdown_started = false;
                    state = countdown;
                }

                break;

            case countdown: {

                led_blue = 1;
                led_green = 0;
                led_red = 1;

                if (!countdown_started) {
                    countdown_duration = (minutes * 60) + seconds;

                    countdown_timer.reset();
                    countdown_timer.start();

                    countdown_started = true;
                }

                int elapsed =
                    std::chrono::duration_cast<std::chrono::seconds>(
                        countdown_timer.elapsed_time()
                    ).count();

                remaining = countdown_duration - elapsed;

                if (remaining < 0) {
                    remaining = 0;
                }

                if (remaining != displayed_remaining) {

                    int remainingMinutes = remaining / 60;
                    int remainingSeconds = remaining % 60;

                    lcd.fillrect(0, 0, 127, 15, 0);

                    lcd.locate(35, 2);
                    lcd.printf("%02d:%02d",
                        remainingMinutes, remainingSeconds);

                    int barWidth = 0;

                    if (countdown_duration > 0) {
                        barWidth =
                            (remaining * 110) / countdown_duration;
                    }

                    lcd.fillrect(9, 18, 119, 25, 0);

                    if (barWidth > 0) {
                        lcd.fillrect(9, 18,
                            9 + barWidth, 25, 1);
                    }

                    displayed_remaining = remaining;
                }

                if (fire_pressed_current) {
                    countdown_timer.stop();
                    state = pause;
                    break;
                }

                if (remaining == 0) {
                    countdown_timer.stop();
                    state = timer_finished;
                }

                break;
            }

            case timer_finished:

                led_blue = 0;
                led_green = 0;
                led_red = 0;

                lcd.locate(35, 8);
                lcd.printf("Timer finished");

                lcd.locate(35, 20);
                lcd.printf("X Exit");

                if (fire_pressed_current) {
                    countdown_started = false;
                    state = home;
                }

                break;

            case pause:

                lcd.locate(48, 0);
                lcd.printf("PAUSED");

                lcd.line(18, 15, 18, 5, 1);
                lcd.line(13, 10, 18, 5, 1);
                lcd.line(23, 10, 18, 5, 1);
                lcd.locate(27, 7);
                lcd.printf("Restart");

                lcd.line(18, 24, 18, 14, 1);
                lcd.line(13, 19, 18, 24, 1);
                lcd.line(23, 19, 18, 24, 1);
                lcd.locate(27, 17);
                lcd.printf("Exit");

                lcd.line(78, 14, 88, 24, 1);
                lcd.line(88, 14, 78, 24, 1);
                lcd.locate(92, 17);
                lcd.printf("Return");

                if (upPressed) {
                    countdown_timer.reset();
                    countdown_timer.start();

                    countdown_started = true;
                    remaining = countdown_duration;

                    state = countdown;
                }
                else if (downPressed) {
                    countdown_timer.stop();
                    countdown_started = false;

                    state = home;
                }
                else if (fire_pressed_current) {
                    countdown_timer.start();
                    state = countdown;
                }

                break;

            case state3:

                lcd.line(110, 3, 110, 16, 1);
                lcd.line(104, 10, 110, 16, 1);
                lcd.line(116, 10, 110, 16, 1);

                break;

            default:
                break;
        }

        ThisThread::sleep_for(16ms);
    }
}
