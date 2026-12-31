// scrolling menu by Alex Story
void Watchy::showMenu(byte menuIndex, bool partialRefresh){
  #ifdef DEBUG
  Serial.println("GUI: Menu");
  #endif
  guiState = MAIN_MENU_STATE;  
  runningApp = mainMenuState;
  display.setFullWindow();
  display.fillScreen(bgColour);
  display.setFont(&FreeMonoBold9pt7b);

  int16_t  x1, y1;
  uint16_t w, h;
  int16_t yPos;
  int16_t startPos=0;

  //Code to move the menu if current selected index out of bounds
  if(menuIndex+MENU_LENGTH>menuOptions){
    startPos=(menuOptions-1)-(MENU_LENGTH-1);
  }
  else{
    startPos=menuIndex;
  }
  for(int i=startPos; i<MENU_LENGTH+startPos; i++){
    yPos = 30+(MENU_HEIGHT*(i-startPos));
    display.setCursor(0, yPos);
    if(i == menuIndex){
      display.getTextBounds(menuItems[i], 0, yPos, &x1, &y1, &w, &h);
      display.fillRect(x1-1, y1-10, 200, h+15, fgColour);
      display.setTextColor(bgColour);
      display.println(menuItems[i]);      
    }else{
      display.setTextColor(fgColour);
      display.println(menuItems[i]);
    }   
  }
  #ifdef DEBUG_TIMING_EXTENSIVE
  Serial.print("Start drawing menu: ");
  Serial.println(millis());
  #endif //DEBUG_TIMING_EXTENSIVE
  display.display(partialRefresh, darkMode);
  #ifdef DEBUG_TIMING_EXTENSIVE
  Serial.print("End drawing menu: ");
  Serial.println(millis());
  #endif //DEBUG_TIMING_EXTENSIVE  
}   //showMenu