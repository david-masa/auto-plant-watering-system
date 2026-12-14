#include <stdio.h>          //標準入出力用のライブラリ、printfを使うために必要
#include <string.h>         //文字列操作用のライブラリ、strcpyやsprintfを使うために必要
#include "pico/stdlib.h"    //picoの標準ライブラリ GPIOやUART,sleepmsなどが使える
#include "hardware/adc.h"   //picoのADCライブラリ
#include "hardware/i2c.h"   //picoのI2Cライブラリ
#include "ssd1306.h"        //OLEDディスプレイ用ライブラリ (参照:https://github.com/daschr/pico-ssd1306)
#include "hardware/gpio.h"  //picoのGPIOライブラリ,割り込み機能などを使うために必要

#define BUTTON_LEFT  16     // GP16ボタン
#define BUTTON_RIGHT 17     // GP17ボタン

#define I2C_PORT i2c0       // 使用するI2C通信回路の指定（0番を使用）
#define PIN_SDA 4           // GP4をSDAに使用
#define PIN_SCL 5           // GP5をSCLに使用

#define SOIL_ADC_PIN 26      // GP26 = ADC0
#define RELAY_PIN    15      // GP15　トランジスタにつながっているが、役割を明確にするためにリレーと表記
    
#define DRY_THRESHOLD  3500     // 乾燥状態の閾値、ADCの値がこの値以上なら乾燥状態と判断
#define WET_THRESHOLD  2500     // 湿った状態の閾値、ADCの値がこの値以下なら湿潤状態と判断

#define PUMP_TIME_MS 3000   // ポンプ動作時間 3秒
#define TEMP_PUMP_TIME_MS 1000   // ポンプ動作時間 1秒

// 測定間隔 6時間 = 6 × 60 × 60秒
#define CHECK_INTERVAL_MS (6ULL * 60ULL * 60ULL * 1000ULL)  // 6時間をミリ秒に変換, ULL(unsigned long long)

uint64_t ms_counter = 0;  // 経過ミリ秒数をカウントする変数、初期値は０に設定

//関数を定義、短いためプロトタイプ宣言ではなくそのまま定義する
void pump_on(void){
    gpio_put(RELAY_PIN, true);      // ポンプをONにする
}

void pump_off(void){
    gpio_put(RELAY_PIN, false);     // ポンプをOFFにする
}

int main()                          // main関数の開始
{
    stdio_init_all();

    //左ボタン (GP16) の初期化
    gpio_init(BUTTON_LEFT);     //GPIOの初期化
    gpio_set_dir(BUTTON_LEFT, GPIO_IN);     //入力に設定
    gpio_pull_up(BUTTON_LEFT);      //内部抵抗を使ってプルアップする

    //右ボタン (GP17) の初期化
    gpio_init(BUTTON_RIGHT);        //GPIOの初期化
    gpio_set_dir(BUTTON_RIGHT, GPIO_IN);        //入力に設定
    gpio_pull_up(BUTTON_RIGHT);     //内部抵抗を使ってプルアップする

    i2c_init(i2c0, 400 * 1000);     // I2C通信の初期化、400kHzで通信 
    gpio_set_function(PIN_SDA, GPIO_FUNC_I2C);      //I2Cを使えるようにするための初期化
    gpio_set_function(PIN_SCL, GPIO_FUNC_I2C);      //I2Cを使えるようにするための初期化
    gpio_pull_up(PIN_SDA);      //内部抵抗を使ってプルアップする
    gpio_pull_up(PIN_SCL);      //内部抵抗を使ってプルアップする

    ssd1306_t disp;             //githubのexampleを参考
    disp.external_vcc=false;        //OLEDディスプレイの電源は外部から供給されるためfalseに設定
    ssd1306_init(&disp, 128, 64, 0x3C, I2C_PORT);
    ssd1306_clear(&disp);   //画面クリア
    ssd1306_show(&disp);    //画面に反映

    // リレー制御用GPIO
    gpio_init(RELAY_PIN);           // GPIOの初期化
    gpio_set_dir(RELAY_PIN, GPIO_OUT);  // 出力に設定

    gpio_init(25);
    gpio_set_dir(25, GPIO_OUT);
    gpio_put(25, 1); //確認テスト

    // 起動時は必ずポンプOFF
    pump_off();

    // ADC初期化
    adc_init();                     // ADCの初期化
    adc_gpio_init(SOIL_ADC_PIN);    //ADCを使えるようにするための初期化
    adc_select_input(0);            // ADC0を使用するように設定

    while (true)
    {

        if(gpio_get(BUTTON_LEFT) == 0){ 
            sleep_ms(20);       //左ボタンが押されたら
            
            if(gpio_get(BUTTON_LEFT) == 0){   //チャタリング対策

                uint16_t soil_value = adc_read();   // ADCの値を読み取る、0～4095の範囲で返ってくる

                char buf[32];   //soil_valueのint型を文字列に変換するためのバッファ
                char soil_status[16];   

                if(soil_value >= DRY_THRESHOLD){
                    strcpy(soil_status, "SUPER DRY");
                } else if (soil_value <= WET_THRESHOLD){
                    strcpy(soil_status, "   WET   ");
                } else {
                    strcpy(soil_status, "   DRY   ");
                }

                ssd1306_clear(&disp); // 前の表示を一度消去
                ssd1306_draw_string(&disp, 0, 0,  1, "+-------------------+"); 
                ssd1306_draw_string(&disp, 0, 56, 1, "+-------------------+"); 
                sprintf(buf, "Soil: %d", soil_value);                           // soil_valueを文字列に変換してbufに格納
                ssd1306_draw_string(&disp, 0, 12, 2, soil_status);              
                ssd1306_draw_string(&disp, 0, 36, 2, buf);
                ssd1306_show(&disp);                                            // 画面に反映

                sleep_ms(3000); // 3秒間表示を維持

                ssd1306_clear(&disp); // 表示を消去
                ssd1306_show(&disp);  // 画面に反映

                while(gpio_get(BUTTON_LEFT) == 0){
                    sleep_ms(10);   //チャタリング対策
                }  
            }
        }

        if(gpio_get(BUTTON_RIGHT) == 0){ 
            sleep_ms(20);       //右ボタンが押されたら
            
            if(gpio_get(BUTTON_RIGHT) == 0){   //チャタリング対策
                pump_on();                      // ポンプをONにする
                sleep_ms(TEMP_PUMP_TIME_MS);     // ポンプを動作させる時間だけ待機
                pump_off();                     // ポンプをOFFにする
            }
            else{
                pump_off();
            }

            while(gpio_get(BUTTON_RIGHT) == 0){     
                sleep_ms(10);   //チャタリング対策
            }  
        }

        if (ms_counter >= CHECK_INTERVAL_MS){       // 6時間ごとに土壌の水分量をチェックする

            uint16_t soil_value = adc_read();   // ADCの値を読み取る、0～4095の範囲で返ってくる

            if (soil_value >= DRY_THRESHOLD){       // 土壌が乾燥している場合、ポンプを動作させる
                pump_on();                  // ポンプをONにする
                sleep_ms(PUMP_TIME_MS);     // ポンプを動作させる時間だけ待機
                pump_off();                 // ポンプをOFFにする
            }
            else{
                pump_off();                 // 土壌が湿っている場合、ポンプをOFFにする
            }

            ms_counter = 0;                 // カウンターをリセットして次の6時間の計測を開始する
        }

    sleep_ms(10);                               
    ms_counter += 10;                           // 10ミリ秒ごとにカウンターを増加させる
    }
    return 0;                                   // main関数の終了
}