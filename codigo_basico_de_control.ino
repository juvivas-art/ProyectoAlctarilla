void setup() {
  Serial.begin(9600);

  pinMode(3, OUTPUT);
  pinMode(4, OUTPUT);
  pinMode(5, OUTPUT);
  pinMode(2, OUTPUT);
  
  digitalWrite(2, LOW);
  digitalWrite(3, LOW);
  digitalWrite(4, LOW);
  digitalWrite(5, LOW);

  Serial.println("Presiona 1 o 2:");
}

void loop() {
  if (Serial.available() > 0) {
    char comando = Serial.read();

    if (comando == '1') {
      digitalWrite(3, HIGH);
      digitalWrite(4, LOW);
      digitalWrite(5, LOW);
      digitalWrite(2, LOW);
      Serial.println("BOMBA REDISTRIBUCION ON");
    }

    else if (comando == '2') {
      digitalWrite(4, HIGH);
      digitalWrite(5, LOW);
      digitalWrite(3,HIGH);
      digitalWrite(2, HIGH);
      Serial.println("BOMBA A CASA 2 ON");
    }
    else if (comando == '3') {
      digitalWrite(4, LOW);
      digitalWrite(5, HIGH);
      digitalWrite(3,LOW);
      digitalWrite(2, LOW);
      Serial.println("BOMBA A CASAS 1");
    }
    else if (comando == '4') {
      digitalWrite(4, LOW);
      digitalWrite(5, LOW);
      digitalWrite(3,LOW);
      digitalWrite(2, HIGH);
      Serial.println("BOMBA RELE");
    }
    else if (comando == '0') {
      digitalWrite(4, LOW);
      digitalWrite(5, LOW);
      digitalWrite(3,LOW);
      digitalWrite(2, LOW);
      Serial.println("OFF");
    }
  }
}