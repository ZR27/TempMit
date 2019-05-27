// include the library code:
#include <LiquidCrystal.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <IRremote.h>
#include <EEPROM.h>
#include <math.h>

const int rs = 4, en = 5, d4 = 6, d5 = 7, d6 = 8, d7 = 9;
LiquidCrystal lcd(rs, en, d4, d5, d6, d7);

const int8_t tempPin = 12;
const int8_t lcdPin = 10;

IRsend irsend;
OneWire oneWire(tempPin);
DallasTemperature sensors(&oneWire);


const uint8_t singal[][18] = {
  //{196, 211, 100, 128, 0, 4, 24, 224, 108, 222, 244, 0, 0, 0, 0, 0, 0, 44},  //233
  //{196, 211, 100, 128, 0, 4, 24, 16, 108, 222, 244, 0, 0, 0, 0, 0, 0, 172},  //243
  //{196, 211, 100, 128, 0, 4, 24, 144, 108, 222, 244, 0, 0, 0, 0, 0, 0, 108}, //253
  {196, 211, 100, 128, 0, 4, 24, 80, 108, 74, 244, 0, 0, 0, 0, 0, 0, 112},   //262
  {196, 211, 100, 128, 0, 4, 24, 80, 108, 158, 174, 0, 0, 0, 0, 0, 0, 222},  //261
  {196, 211, 100, 128, 0, 4, 24, 208, 108, 158, 244, 0, 0, 0, 0, 0, 0, 108}, //271
  {196, 211, 100, 128, 0, 4, 24, 48, 108, 158, 244, 0, 0, 0, 0, 0, 0, 236},  //281
  {196, 211, 100, 128, 0, 4, 24, 176, 108, 158, 244, 0, 0, 0, 0, 0, 0, 28},  //291
};

const uint8_t singalOff[] = {196, 211, 100, 128, 0, 0, 24, 208, 108, 190, 12, 0, 0, 0, 0, 0, 0, 216};
const int singalName[] = {262, 261, 271, 281, 291};
int singalCount = sizeof(singalName) / sizeof(singalName[0]);

float range = 0.35;
float ideal = 27.4;
//int loopNum = 0;
float addon[] = {0, 0, 0, 0, 0.1, 0, 0.1, 0, 0.1};
unsigned long lastTime = 0;
uint8_t normColdIdx = 1;
uint8_t normWarmIdx = 2;
const int cmdInterval=5*60;
//const int cmdInterval = 20;
unsigned long lastPress = 0;
uint8_t cmdIdx = normColdIdx-1;
float curTemp = 0;
uint8_t menu = 1;
int bright[] = {100, 50, 5, 0};
uint8_t brightIdx = 1;
uint8_t autoOff=0;
bool isOff = false;
float tempOffset = -0.8;
float tempArr[5] = {};
int8_t tempIdx=-1;
float rtTemp = 0;
uint8_t lastLcd = 0;

bool pressed = false;

void setup()
{
  
  pinMode(13, OUTPUT);
  pinMode(lcdPin, OUTPUT);
  analogWrite(lcdPin, bright[brightIdx]);
  loadSettings();
  Serial.begin(9600);
  //lcd
  lcd.begin(16, 2);
  attachInterrupt(0, onPress, CHANGE);
  //digitalWrite(13, LOW);
  //attachInterrupt(0, onRelease, FALLING);
  analogWrite(13, 20);
  send(cmdIdx);
}

void loop()
{
  //analogWrite(10, 2000);
  analogWrite(13, 20);
  adjustLcdBright();
  checkButton();
  checkTemperature();
  //send(2);
  sleep(2000);


    
}

void checkTemperature()
{
  checkOff();
  findNorm();
  curTemp = getTemperature()+tempOffset;
  showStatus();
  
  if(!isOff)
  {
    if (curTemp > idealTemp() + range)
      colder();
    else if (curTemp < idealTemp() - range)
      warmer();
    else
      normal();
  }
}

void showStatus()
{
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(""); lcd.print(curTemp);
  lcd.print(isOff ? " off " : "     ");
  lcd.print(rtTemp);  
  
  lcd.setCursor(0, 1);
  lcd.print(idealTemp()); lcd.print(" "); lcd.print(singalName[cmdIdx]); lcd.print(" "); lcd.print(hours());lcd.print("h");

}
void colder()
{
  if ((lastTime == 0 || (millis() - lastTime) / 1000 > cmdInterval) && cmdIdx > 0)
  {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Too Hot, Set to");
    lcd.setCursor(0, 1);
    cmdIdx == 0 ? lcd.print(singalName[cmdIdx]) : lcd.print(singalName[cmdIdx - 1]);
    cmdIdx == 0 ? send(cmdIdx) : send(--cmdIdx);
    //send(--cmdIdx);
  }
}

void warmer()
{
  if ((lastTime == 0 || (millis() - lastTime) / 1000 > cmdInterval) && cmdIdx < singalCount - 1)
  {

    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Too Cold, Set to");
    lcd.setCursor(0, 1);
    cmdIdx == singalCount - 1 ? lcd.print(singalName[cmdIdx]) : lcd.print(singalName[cmdIdx + 1]);
    cmdIdx == singalCount - 1 ? send(cmdIdx) : send(++cmdIdx);

    //send(++cmdIdx);
  }
}

void normal()
{
  if (cmdIdx < normColdIdx && curTemp <= idealTemp())
  {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Great, reset back to");
    lcd.setCursor(0, 1);
    cmdIdx = normColdIdx;
    lcd.print(singalName[cmdIdx]);
    send(cmdIdx);
  }
  if (cmdIdx > normWarmIdx && curTemp >= idealTemp())
  {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Great, reset back to");
    lcd.setCursor(0, 1);
    cmdIdx = normWarmIdx;
    lcd.print(singalName[cmdIdx]);
    send(cmdIdx);
  }

}

float getTemperature()
{
  sensors.requestTemperatures();
  float rt = sensors.getTempCByIndex(0);
  tempArr[tempIdx++] = rt;
  if(tempIdx>4)
    tempIdx = 0;
  rtTemp = rt + tempOffset;
  float re = 0;
  int c =0;
  for(int i=0; i<5; i++)
  {
    float v = tempArr[i];
    if(v<10 || v>40)
      continue;
    re += v;
    c++;
  }
  if(c > 0)
    return re/c;
  return 0;
}

void send(int idx)
{
  sendArr(&(singal[idx][0]));
  /*
  unsigned int re[292] = {3400, 1750};
  int x = 2;
  for (int i = 0; i < 18; i++)
  {
    int v = singal[idx][i];
    for ( int c = 7; c >= 0; c--)
    {
      int k = v >> c;
      re[x++] = 450;
      if ( k & 1)
        re[x++] = 1300;
      else
        re[x++] = 400;
    }
  }
  re[x++] = 400;
  re[x++] = 17100;

  irsend.sendRaw(re, sizeof(re) / sizeof(re[0]), 38);
  irsend.sendRaw(re, sizeof(re) / sizeof(re[0]), 38);
  irsend.sendRaw(re, sizeof(re) / sizeof(re[0]), 38);
  irsend.sendRaw(re, sizeof(re) / sizeof(re[0]), 38);

  //sleep(500);
  
  //irsend.sendRaw(re, sizeof(re) / sizeof(re[0]), 38);
  //irsend.sendRaw(re, sizeof(re) / sizeof(re[0]), 38);
  lastTime = millis();
  */
}

void sendArr(uint8_t *arr)
{
 
  unsigned int re[292] = {3400, 1750};
  int x = 2;
  for (int i = 0; i < 18; i++)
  {
    int v = arr[i];
    for ( int c = 7; c >= 0; c--)
    {
      int k = v >> c;
      re[x++] = 450;
      if ( k & 1)
        re[x++] = 1300;
      else
        re[x++] = 400;
    }
  }
  re[x++] = 400;
  re[x++] = 17100;

  irsend.sendRaw(re, sizeof(re) / sizeof(re[0]), 38);
  irsend.sendRaw(re, sizeof(re) / sizeof(re[0]), 38);
  irsend.sendRaw(re, sizeof(re) / sizeof(re[0]), 38);
  irsend.sendRaw(re, sizeof(re) / sizeof(re[0]), 38);

  //sleep(500);
  
  //irsend.sendRaw(re, sizeof(re) / sizeof(re[0]), 38);
  //irsend.sendRaw(re, sizeof(re) / sizeof(re[0]), 38);
  lastTime = millis();

}

float hours()
{
  return millis() / 1000.0 / 60 / 60;
}

float idealTemp()
{
  float re = ideal;
  for (int i = 0; i < hours() && i < sizeof(addon) / sizeof(addon[0]); i++)
    re += addon[i];
  return re;
}

void findNorm()
{
  float idealNow = idealTemp();
  for (int i = 0; i < sizeof(singalName) / sizeof(singalName[0]) && idealNow > singalName[i] / 10; i++)
    normColdIdx = i;

  for (int i = sizeof(singalName) / sizeof(singalName[0]) - 1; i >= 0 && idealNow < singalName[i] / 10; i--)
    normWarmIdx = i;
  //Serial.print("normCold:");  Serial.print(singalName[normColdIdx]);
  //Serial.print("\nnormWarm:");  Serial.print(singalName[normWarmIdx]);
}


void onPress()
{
  pressed = digitalRead(2);
  return;
  
}

void sleep(int ms)
{
  long last = millis();
  while(millis() - last < ms && !pressed)
    delay(1);
}

void checkButton()
{
  if(pressed)
  {
    lastPress = millis();
    if(lastLcd < 50)
    {
      adjustLcdBright();
      return;
    }
    //lcd.clear();lcd.print("Pressed");
    showMenu();
    int old = menu;
    while(digitalRead(2))
    {
      if(millis() - lastPress > 1100)
      {
        lastPress = millis();
        menu++;
        if(menu>8)
          menu = 1;
        showMenu(); 
      }
    }
    if(old == menu)
    {
      adjustOption();
    }
    sleep(2000);
  }
}

void checkOff()
{
  if(autoOff>0 && !isOff)
  {
    if(hours() >= autoOff)
    {
      turnOff();
    }
  }
}

void turnOff()
{
  sendArr(singalOff);
  isOff = true;
}
void showMenu()
{
  lcd.clear();
  adjustLcdBright();
  if(menu == 1)
  {
    lcd.print("Ideal:");
    lcd.setCursor(0, 1);
    lcd.print(idealTemp());
  }
  else if(menu == 6)
  {
    lcd.print("Range: ");
    lcd.setCursor(0, 1);
    lcd.print(range);
  }
  else if(menu == 3)
  {
    lcd.print("Resend:");
    lcd.setCursor(0, 1);
    lcd.print(singalName[cmdIdx]);
  }
  else if(menu == 4)
  {
    lcd.print("LCD:");
    lcd.setCursor(0, 1);
    lcd.print(bright[brightIdx]);
  }
  else if(menu == 5)
  {
    lcd.print("Auto off:");
    lcd.setCursor(0, 1);
    lcd.print(autoOff);lcd.print("h");
  }
  else if(menu == 2)
  {
    lcd.print(isOff ? "Turn ON" : "Turn OFF");
    lcd.setCursor(0, 1);
    //lcd.print(isOff ? "OFF" : "ON");
  }
  else if(menu == 7)
  {
    lcd.print("Offset:");
    lcd.setCursor(0, 1);
    lcd.print(tempOffset); lcd.print(" ");lcd.print(getTemperature()+tempOffset);
  }
  else if(menu == 8)
  {
    lcd.print("Reset Settings");
    lcd.setCursor(0, 1);
    //lcd.print(tempOffset); lcd.print(" ");lcd.print(getTemperature()+tempOffset);
  }
}

void adjustOption()
{
  lcd.clear();
  if(menu == 1)
  {
    ideal += 0.1;
    if (ideal > 28.4)
      ideal = 26.2;
    EEPROM.put(0, ideal);
    //lcd.print(idealTemp());
  }
  else if(menu == 6)
  {
    range += 0.05;
    if(range > 0.6)
      range = 0.1;
  }
  else if(menu == 3)
  {
    send(cmdIdx);
    isOff = false;
  }
  else if(menu == 4)
  {
    brightIdx++;
    if(brightIdx >= sizeof(bright)/sizeof(bright[0]))
      brightIdx = 0;
    analogWrite(lcdPin, bright[brightIdx]);
  }
  else if(menu == 5)
  {
    autoOff++;
    if(autoOff >= 11)
      autoOff = 0;
  }  
  else if(menu == 2)
  {
    if(isOff)
    {
      send(cmdIdx);
      isOff = false;
    }
    else
      turnOff();
  }
  else if(menu == 7)
  {
    tempOffset += 0.1;
    if(tempOffset > 0.5)
      tempOffset = -1;
  }
  else if(menu == 8)
  {
    autoOff = 0;
    ideal = 27.4;
    range = 0.35;
    tempOffset = -0.8;
  }
  saveSettings();
  showMenu();
}

void adjustLcdBright()
{
  if(millis() - lastPress < 30*1000)
  {
    if(lastLcd != 50)
    {
      lastLcd = 50;
      analogWrite(lcdPin, 50);
    }
  }
  else if (millis() - lastPress >= 30*60*1000L)
  {
    if(lastLcd != 0)
    {
      lastLcd = 0;
      analogWrite(lcdPin, 0);
    }
  }
  else
  {
    if(lastLcd != 5)
    {
      lastLcd = 5;
      analogWrite(lcdPin, 5);
    }
  }
}

void saveSettings()
{
  int i = 0;
  EEPROM.put(i, ideal);
  i += sizeof(ideal);
  EEPROM.put(i, range);
  i += sizeof(range);
  EEPROM.put(i, tempOffset);
  i += sizeof(tempOffset);
  EEPROM.put(i, autoOff);
  i += sizeof(autoOff);
}

void loadSettings()
{
  float f = 0;
  int i = 0;
  EEPROM.get(8, f);
  if(isnan(f))
  {
    saveSettings();
  }

  EEPROM.get(i, ideal);
  i += sizeof(ideal);
  EEPROM.get(i, range);
  i += sizeof(range);
  EEPROM.get(i, tempOffset);
  i += sizeof(tempOffset);
  EEPROM.get(i, autoOff);
  i += sizeof(autoOff);

}
