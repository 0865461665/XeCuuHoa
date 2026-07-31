#include <WiFi.h>
#include <PubSubClient.h>
#include <ESP32Servo.h>

// ===== WIFI =====
const char* ssid = "newtwo";
const char* password = "newtwo123";

// ===== MQTT =====
const char* mqtt_server = "broker.emqx.io";
const char* mqtt_user = "robot";
const char* mqtt_pass = "12345";

WiFiClient espClient;
PubSubClient client(espClient);

// ===== MODE =====
bool controlMode = true; // true = MANUAL, false = AUTO

// ===== SERVO =====
Servo myServo;
int servoPin = 17;

// ===== MOTOR =====
#define IN1 25
#define IN2 27
#define IN3 14
#define IN4 12

// ===== PUMP =====
#define PUMP_PIN 26

// ===== AUTO FIRE =====
#define FLAME_SENSOR 5
int lastState = HIGH;
// tạo biến angle kiểu số nguyên để lưu góc hiện tại của servo, ban đầu là 90 độ
int angle = 90;
// lưu hướng quay hiện tại của servo, true → servo đang quay theo hướng tăng góc, false → servo đang quay theo hướng giảm góc
bool increasing = true;

// ================= WIFI =================
void setup_wifi() {
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
  }
}

// ===== SERVO QUAY CHẬM =====
void moveSlow(int target) {
  int current = myServo.read();
  // cho servo quay chậm từ góc hiện tại đến góc mục tiêu.
  if (current < target) {
    for (int i = current; i <= target; i++) {
      myServo.write(i);
      delay(12);
    }
  } else {
    // giảm dần góc servo từ vị trí hiện tại về góc mục tiêu để servo quay chậm theo chiều ngược lại
    for (int i = current; i >= target; i--) {
      myServo.write(i);
      delay(12);
    }
  }
}

// ================= MOTOR =================

// DỪNG
void stopCar() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);
}

// TIẾN
void forward() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
}

// LÙI
void backward() {
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);
}

// TRÁI
void left() {
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
}

// PHẢI
void right() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);
}

// ===== CHÉO =====

// TIẾN TRÁI
void forward_left() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
}

// TIẾN PHẢI
void forward_right() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);
}

// LÙI TRÁI
void backward_left() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);
}

// LÙI PHẢI
void backward_right() {
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);
}

// ================= CALLBACK (tên topic nhận dữ liệu, dữ liệu nhận được từ topic dưới dạng byte, độ dài dữ liệu topic) =================
// callback() là hàm tự động chạy khi ESP32 nhận được dữ liệu MQTT.
void callback(char* topic, byte* payload, unsigned int length) {
  String msg = "";
  // Đầu tiên chương trình ép từng phần tử trong mảng byte payload[] sang kiểu char, sau đó nối từng ký tự lại để tạo thành chuỗi String msg
  for (int i = 0; i < length; i++) {
    msg += (char)payload[i];
  }
  // Chuyển topic từ kiểu char* sang kiểu String
  String topicStr = String(topic);
  Serial.println(topicStr + " | " + msg);

  // ===== MODE =====
  // Esp32 nhận dữ liệu từ topic esp32/control/mode
  if (topicStr == "esp32/control/mode") {

    if (msg == "manual") {
      // Chuyển sang chế độ điều khiển tay
      controlMode = true;
      Serial.println("MODE: MANUAL");
    } 
    else if (msg == "auto") {
      // Chuyển sang chế độ tự động
      controlMode = false;
      Serial.println("MODE: AUTO");
      // Dừng xe
      stopCar();
      // Tắt bơm
      digitalWrite(PUMP_PIN, LOW);
      // Servo quay về góc 90 độ
      myServo.write(90);
      angle = 90;
      // đặt servo quay theo hướng tăng góc, tức quay về một hướng cố định ban đầu
      increasing = true;
    }

    return;
  }

  // ===== CHẶN AUTO =====
  // Nghĩa là: if (controlMode == false) nếu đang ở AUTO thì thoát khỏi callback luôn
  if (!controlMode) return;

  // ===== XE =====
  // Kiểm tra xem dữ liệu MQTT nhận được có thuộc topic đó không
  if (topicStr == "esp32/control/car") {

    if (msg == "forward") forward();
    else if (msg == "backward") backward();
    else if (msg == "left") left();
    else if (msg == "right") right();

    else if (msg == "forward_left") forward_left();
    else if (msg == "forward_right") forward_right();
    else if (msg == "backward_left") backward_left();
    else if (msg == "backward_right") backward_right();

    else if (msg == "stop") stopCar();
  }

  // ===== SERVO =====
  else if (topicStr == "esp32/control/servo") {
    if (msg == "servo_left") moveSlow(150);
    else if (msg == "servo_center") moveSlow(90);
    else if (msg == "servo_right") moveSlow(45);
  }

  // ===== PUMP =====
  else if (topicStr == "esp32/control/pump") {
    if (msg == "pump_on") digitalWrite(PUMP_PIN, HIGH);
    else if (msg == "pump_off") digitalWrite(PUMP_PIN, LOW);
  }
}

// ================= MQTT =================
void reconnect() {
  // Nếu ESP32 chưa kết nối MQTT thì sẽ liên tục thử kết nối lại, đồng thời tạo một tên client ID ngẫu nhiên cho ESP32
  while (!client.connected()) {
    String clientId = "ESP32_" + String(random(1000,9999));

    // Kết nối ESP32 tới MQTT Broker, tên thiết bị (clientId), username MQTT (mqtt_user), password MQTT (mqtt_pass)
    if (client.connect(clientId.c_str(), mqtt_user, mqtt_pass)) {
      client.subscribe("esp32/control/car");
      client.subscribe("esp32/control/servo");
      client.subscribe("esp32/control/pump");
      client.subscribe("esp32/control/mode");
      client.subscribe("esp32/status/fire"); 
    } else {
      delay(3000);
    }
  }
}

// ================= SETUP =================
void setup() {
  Serial.begin(115200);

  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);
  stopCar();

  pinMode(PUMP_PIN, OUTPUT);
  digitalWrite(PUMP_PIN, LOW);

  pinMode(FLAME_SENSOR, INPUT);

  setup_wifi();

  client.setServer(mqtt_server, 1883);
  client.setCallback(callback);

  myServo.attach(servoPin);
  myServo.write(90);
}

// ================= LOOP =================
void loop() {
  // Nếu ESP32 bị mất kết nối MQTT thì gọi hàm reconnect() để kết nối lại
  if (!client.connected()) {
    reconnect();
  }
  client.loop();

  // ===== ĐỌC CẢM BIẾN (luôn đọc) =====
  int currentState = digitalRead(FLAME_SENSOR);

  // ===== LUÔN GỬI TRẠNG THÁI (manual + auto) =====
  if (currentState != lastState) {

    if (currentState == LOW) {
      Serial.println("Co lua");
      client.publish("esp32/status/fire", "Co lua");
    } else {
      Serial.println("Khong co lua");
      client.publish("esp32/status/fire", "Khong co lua");
    }

    lastState = currentState;
  }

  // ===== AUTO MODE =====
  if (!controlMode) {

    if (currentState == LOW) {

      Serial.println("AUTO: Bat bom + quay servo");

      // bật bơm
      digitalWrite(PUMP_PIN, HIGH);

      // quay servo
      myServo.write(angle);

      if (increasing) {
        // Nếu servo đang quay theo hướng tăng góc thì tăng thêm 2 độ, khi đạt 150 độ thì đổi hướng sang giảm góc
        angle += 2;
        if (angle >= 150) increasing = false;
      } else {
        // Ngược lại, giảm 2 độ cho đến khi đạt 30 độ thì đổi hướng tăng góc.
        angle -= 2;
        if (angle <= 30) increasing = true;
      }

      delay(20);

    } else {

      // không có lửa
      digitalWrite(PUMP_PIN, LOW);
      myServo.write(90);

      delay(50);
    }
  }

  // ===== MANUAL MODE =====
  else {
    // không làm gì
    // servo + pump do MQTT callback điều khiển
  }
}