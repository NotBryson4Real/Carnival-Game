#include <HX711.h>
#include <AdafruitIO_WiFi.h>
#include <SPI.h>
#include <Wire.h>
#include <FastLED.h>
#include <Adafruit_GFX.h>
#include <Adafruit_NeoMatrix.h>
#include <Adafruit_NeoPixel.h>

#define clockPin    2
#define LEDdataPin     3
#define PIN 4 //screen pin
#define StrainGaugedataPin 5
#define AIO_USERNAME      "NotBryson"                       // Enter Username
#define AIO_KEY           ""                            // Enter Key
#define WIFI_SSID         "brysonpc"                          // Enter WiFi SSID  [note that Enterprise WiFi is not supported]
#define WIFI_PASS         "password"                          // Enter WiFi Password
#define USE_AIRLIFT
#define AIO_FEED_SCORE    "current-player-score"
#define AIO_FEED_NAME     "current-player-name"
#define AIO_FEED_1_NAME "1st-place-name"
#define AIO_FEED_1_SCORE "1st-place-score"
#define AIO_FEED_2_NAME "2nd-place-name"
#define AIO_FEED_2_SCORE "2nd-place-score"
#define AIO_FEED_3_NAME "3rd-place-name"
#define AIO_FEED_3_SCORE "3rd-place-score"
#define NUM_LEDS 150              //Change number of LEDs to the number of LEDs you want to work on
#define LED_TYPE WS2811
#define COLOR_ORDER GRB
#define BRIGHTNESS  64

#define DEBUG_SCORE
//#define DEBUG_MOTOR

#define ENABLE_IO

CRGB leds[NUM_LEDS];
bool dataRecieved = false;

// Define motor control and enable pins
const int motorPin1 = 6;  // Input pin for motor direction
const int motorPin2 = 7;  // Input pin for motor direction
const int enablePin = 9;  // Enable pin for PWM speed control

// IOT 
String FirstPlaceName = "";
String SecondPlaceName = "";
String ThirdPlaceName = "";
String CurrentPlaceName = "";

int FirstPlaceScore = 0;
int SecondPlaceScore = 0;
int ThirdPlaceScore = 0;
//int CurrentPlaceScore = 0;

// Matrix configuration parameters
Adafruit_NeoMatrix matrix = Adafruit_NeoMatrix(32, 8, PIN,
  NEO_MATRIX_TOP + NEO_MATRIX_LEFT + NEO_TILE_TOP + NEO_TILE_LEFT +
  NEO_MATRIX_COLUMNS + NEO_MATRIX_ZIGZAG,
  NEO_GRB + NEO_KHZ800);

// Constructors
AdafruitIO_WiFi aio(AIO_USERNAME, AIO_KEY, WIFI_SSID, WIFI_PASS, SPIWIFI_SS, SPIWIFI_ACK, SPIWIFI_RESET, NINA_GPIO0, &SPI);
AdafruitIO_Feed *feed_SCORE = aio.feed(AIO_FEED_SCORE);
AdafruitIO_Feed *feed_NAME = aio.feed(AIO_FEED_NAME);
AdafruitIO_Feed *feed_1_name = aio.feed(AIO_FEED_1_NAME);
AdafruitIO_Feed *feed_1_score = aio.feed(AIO_FEED_1_SCORE);
AdafruitIO_Feed *feed_2_name = aio.feed(AIO_FEED_2_NAME);
AdafruitIO_Feed *feed_2_score = aio.feed(AIO_FEED_2_SCORE);
AdafruitIO_Feed *feed_3_name = aio.feed(AIO_FEED_3_NAME);
AdafruitIO_Feed *feed_3_score = aio.feed(AIO_FEED_3_SCORE);

HX711 scale;
float calibration_factor = (1094376.0/200); // Adjust this value based on your calibration

char FullName[33];

void setup() {

  Serial.begin(115200);

  ////////////////AIO SETUP/////////////
  while(!Serial);  // wait for serial connection
  Serial.println("Connecting to Adafruit IO...");
  #ifdef ENABLE_IO
    aio.connect();  // connect to Adafruit IO service
  #endif
  delay(3000);
  Serial.print("...status = ");
  Serial.print(aio.status());
  Serial.print(" / ");
  Serial.print(AIO_CONNECTED);
  Serial.print(" ---> ");
  Serial.println(aio.statusText());

  /////////////////////////////////////////

  scale.begin(StrainGaugedataPin, clockPin);
  scale.set_scale(1.00);
  scale.tare();

  // LED INIT
  FastLED.addLeds<NEOPIXEL, LEDdataPin>(leds, NUM_LEDS);
  #ifdef DISABLE_IO
    aio.run();
  #endif
  // RFID INIT
  Wire.begin(8);                      // Set the brotha (or Secondary) channel to 8 
  Wire.onReceive(receiveEvent);       // Setup a function to receive data when it comes in

  // Set motor control pins and enable pin as outputs
  pinMode(motorPin1, OUTPUT);
  pinMode(motorPin2, OUTPUT);
  pinMode(enablePin, OUTPUT);
  
  // Initialize with the motor stopped
  digitalWrite(enablePin, LOW);
}

void loop() {
dataRecieved = false;
  // digitalWrite(motorPin1, HIGH);
  // digitalWrite(motorPin2, LOW);
  // analogWrite(enablePin, 255);
  // delay(5000);
  // analogWrite(enablePin, 120);
  // Serial.println("looping");

 waitState();
 gameState();
 iotState();

}

///////////////MAIN GAME LOOP FUNCTIONS//////////////
void waitState(){
  Serial.println("Wait State");
  while (dataRecieved == false){
  show_leds(1);

  delay(50); 
//    displayScrollingMessage("Scan to play", 50); // Scroll "Scan to play" across the display 
 
  }
}

void gameState(){
  unsigned long Time = millis();
  unsigned long last_score_time = millis();

  Serial.println("Game State");
  int CurrentPlaceScore = 0;

  while (millis()-Time < 60 * 1000){   
    motorCode(CurrentPlaceScore);

    show_leds(0);

    float weight = scale.get_units() / calibration_factor;

    Serial.println(weight);

    if (weight > 0.80) {
      if(millis() - last_score_time >= 2 * 1000) {
        last_score_time = millis();

        CurrentPlaceScore += 200;
        feed_SCORE->save(CurrentPlaceScore);
      
        #ifdef DEBUG_SCORE
          Serial.print("Weight: ");
          Serial.println(weight);
          Serial.print("Score: ");
          Serial.println(CurrentPlaceScore);
        #endif
      }
    }
  }

   #ifdef DEBUG_SCORE
      Serial.print("Score: ");
      Serial.println(CurrentPlaceScore);
      Serial.print("Balls: ");
      Serial.println(CurrentPlaceScore / 200);
    #endif

  CurrentPlaceScore = min(CurrentPlaceScore,1000);

  checkPlacing(CurrentPlaceScore);

  analogWrite(enablePin,2); // set motor speed so low it doesnt spin during wait state
}

void iotState(){
  Serial.println("IOT State");
  // Connect to Adafruit IO / WiFi if needed
  if(aio.status() < AIO_CONNECTED) {
    aio.connect();
    delay(1000);
    Serial.print("Reconnecting ---> ");
    Serial.print(aio.status());
    Serial.print(" / ");
    Serial.print(AIO_CONNECTED);
    Serial.print(" ---> ");
    Serial.println(aio.statusText());
  //    float weight = scale.get_units()/calibration_factor;
  }
  aio.run();
}

/////////////////////////////////////////////////////

void receiveEvent(int x) {
  Serial.println(F("**Start Transmission**"));

  // Pull all data from buffer
  int i = 0;
  while (Wire.available()) {
    FullName[i] = Wire.read();
    i = i + 1;
  }
  while (i < 33){
    FullName[i] = 0;
    i = i + 1;
  }
  
  Serial.println(String(FullName));
  dataRecieved = true;
  Serial.println(F("**End Transmission**\n"));
  CurrentPlaceName = String(FullName);
  int CurrentPlaceScore = 0;
  feed_SCORE->save(CurrentPlaceScore);
  feed_NAME->save(CurrentPlaceName); 
}

////////////////////MISC FUNCTIONS/////////////////////

void show_leds(int state) {
  CRGB color = CRGB::Black;

  if(state == 0) {
    color = CRGB::Blue;
  } else {
    color = CRGB::Green;
  }

  for(int index = 0; index < 150;index ++) {
    leds[index] = sin(2.0 * 3.14 / 10.0 * index + millis() * 2.0 * 3.14 / 1000.0 / 5.0) >= 0.5 ? color : CRGB::Black;
  }
  
  FastLED.show();
}

void checkPlacing(int CurrentPlaceScore){

  if (CurrentPlaceScore >= FirstPlaceScore){
    ThirdPlaceScore = SecondPlaceScore;
    SecondPlaceScore = FirstPlaceScore;
    FirstPlaceScore = CurrentPlaceScore;

    ThirdPlaceName = SecondPlaceName;
    SecondPlaceName = FirstPlaceName;
    FirstPlaceName = CurrentPlaceName;
    }
  else if(CurrentPlaceScore >= SecondPlaceScore){
    ThirdPlaceScore = SecondPlaceScore;
    SecondPlaceScore = CurrentPlaceScore;

    ThirdPlaceName = SecondPlaceName;
    SecondPlaceName = CurrentPlaceName;
  }
  else if(CurrentPlaceScore >= ThirdPlaceScore){
    ThirdPlaceScore = CurrentPlaceScore;

    ThirdPlaceName = CurrentPlaceName;
  }

  feed_1_name->save(FirstPlaceName);
  feed_1_score->save(FirstPlaceScore);
  feed_2_name->save(SecondPlaceName);
  feed_2_score->save(SecondPlaceScore);
  feed_3_name->save(ThirdPlaceName);
  feed_3_score->save(ThirdPlaceScore);
}

void motorCode(int CurrentPlaceScore){
  if (CurrentPlaceScore == 0) {
    // Motor spins in one direction
    spin_motor(-105,false);
  } else if (CurrentPlaceScore >= 200 && CurrentPlaceScore < 400) {
    // Random direction, a little faster
    spin_motor(105,false);
  } else if (CurrentPlaceScore >= 400 && CurrentPlaceScore < 600) {
    // Random direction, even faster
    spin_motor(-120,false);
  } else if (CurrentPlaceScore >= 600 && CurrentPlaceScore < 800) {

    spin_motor(120,false);
  } else  {
    // Random direction, speed, or stop
      spin_motor((random(0,2) == 0 ? -1 : 1) * random(100,200),true);
  }
}

unsigned long motor_time = millis();
int old_velocity = 0;

void spin_motor(int velocity,bool random) {
  digitalWrite(motorPin1, velocity >= 0 ? HIGH : LOW);
  digitalWrite(motorPin2, velocity >= 0 ? LOW : HIGH);

  if((velocity == 0 || old_velocity != velocity) && !random) {
    motor_time = millis();
    old_velocity = velocity;
  }

  if(motor_time - millis() >  75000) {
      analogWrite(enablePin,abs(velocity));
  } else {
    digitalWrite(enablePin,HIGH);
    Serial.println("CHANGING");
  }
 
  #ifdef DEBUG_MOTOR
    Serial.println(abs(velocity));
    Serial.println(velocity >= 0 ? HIGH : LOW);
  #endif
}