import urandom

class Enemies:
    global game
    state = 0
    
    #state = 1 on destroy player 1
    #state = 2 on destroy player 2
    
    #state = 3 dead
    
    damage = 0
    chararter_width = 0
    
    def __init__(self):
        self.data = []
        self.data2 = []
        self.numLeds = 0
        self.bubbleTotalWidth = 8
        self.bbw_ch1 = 0
        self.bbw_ch2 = 0
        self.currentColor = 1
        self.currentColor2 = 2
        self.game = None
        self.centerLedID = 0
        self.delayTimer1 = 0.0
        self.delayTimer2 = 0.0
        self.pendingBreaks1 = 0
        self.pendingBreaks2 = 0
        self.indicator_timer = 0.0
        self.indicator_offset = 0
        self.indicator_length = 7

    def Init(self, game, chararter_width, numLeds):    
        self.chararter_width = chararter_width
        self.game = game
        self.data = []
        self.data2 = []
        self.Restart()
        self.numLeds = numLeds

    def Restart(self):
        self.bbw_ch1 = 0
        self.bbw_ch2 = 0
        self.currentColor = urandom.randint(1, 3)
        self.currentColor2 = urandom.randint(1, 3)
        self.state = 0
        self.data = []
        self.data2 = []
        self.delayTimer1 = 0.0
        self.delayTimer2 = 0.0
        self.pendingBreaks1 = 0
        self.pendingBreaks2 = 0
        self.indicator_timer = 0.0
        self.indicator_offset = 0

    def UpdateDraw(self, ch, centerLedID):
        self.centerLedID = centerLedID
        
        if ch == 1:
            if self.bbw_ch1 >= self.get_block_width(self.currentColor):
                self.set_new_bubble1()
                self.bbw_ch1 = 0            
            else:
                self.bbw_ch1 += 1
        else:
            if self.bbw_ch2 >= self.get_block_width(self.currentColor2):
                self.set_new_bubble2()
                self.bbw_ch2 = 0
            else:
                self.bbw_ch2 += 1

        self.destroy_line(ch)
        self.add_line(ch)
        self.add_line(ch)
        self.Draw(centerLedID)

    def Update(self, deltaTime):
        if self.delayTimer1 > 0:
            self.delayTimer1 -= deltaTime
            if self.delayTimer1 <= 0:
                self.delayTimer1 = 0
                if len(self.data) > 0:
                    self.destroy_last_color1(self.data[-1])
                    self.Draw(self.centerLedID)
                    self.pendingBreaks1 -= 1
                    if self.pendingBreaks1 > 0:
                        self.delayTimer1 = 0.1

        if self.delayTimer2 > 0:
            self.delayTimer2 -= deltaTime
            if self.delayTimer2 <= 0:
                self.delayTimer2 = 0
                if len(self.data2) > 0:
                    self.destroy_last_color2(self.data2[-1])
                    self.Draw(self.centerLedID)
                    self.pendingBreaks2 -= 1
                    if self.pendingBreaks2 > 0:
                        self.delayTimer2 = 0.1
        
        # Update indicator animation
        self.indicator_timer += deltaTime
        if self.indicator_timer >= 0.4:
            self.indicator_timer = 0.0
            self.indicator_offset = (self.indicator_offset + 1) % self.indicator_length
        
    def CleanLeds(self, centerLedID: int, from_: int, to: int, ch:int , c:int):
        self.centerLedID = centerLedID
        if ch == 2:
            firstMid = centerLedID - len(self.data2)-2
#             self.game.strip.set_pixel_line(from_, firstMid, (0,0,0))
            for a in range(from_, firstMid):
                # Pattern: 3 on, 1 off. Gap moves right (index increases)
                if (a - self.indicator_offset) % self.indicator_length == 0:
                    self.SetLed2(a, 0)
                else:
                    self.SetLed2(a, c)
        else:
            lastMid = centerLedID + len(self.data)+2        
#             self.game.strip.set_pixel_line(lastMid, to, (0,0,0))
            for a in range(lastMid, to):
                # Pattern: 3 on, 1 off. Gap moves left (index decreases)
                if (a + self.indicator_offset) % self.indicator_length == 0:
                    self.SetLed2(a, 0)
                else:
                    self.SetLed2(a, c)

    def Draw(self, centerLedID : int):
        ledId = 0
        c = 0
        for colorID in self.data:                
            ledID = ledId + centerLedID+2
            if ledID > self.numLeds - self.chararter_width:
                self.game.Win(2)
                return
            self.SetLed(ledID, colorID)
#             self.game.ledsData[ledID] = c
            ledId += 1

        ledId = 0
        for colorID in self.data2:                
            ledID = centerLedID - ledId-2
            if ledID < self.chararter_width:
                self.game.Win(1)
                return
            self.SetLed(ledID, colorID)
#             self.game.ledsData[ledID] = c
            ledId += 1
            
    def AnimHit(self):
        if(self.state==1):
            self.game.centerLedID = self.game.centerLedID - 1
        else:
            self.game.centerLedID = self.game.centerLedID + 1
        self.damage = self.damage -1
        if self.damage <=0:
            self.state = 0
        else:
            self.Draw(self.game.centerLedID)
        
    def destroy_line(self, ch):
        if ch == 1 and len(self.data) > 0:
            self.data.pop()
        elif ch == 2 and len(self.data2) > 0:
            self.data2.pop()

    def add_line(self, ch):
        if ch == 1:
            self.data.insert(0, self.currentColor)
        else:
            self.data2.insert(0, self.currentColor2)

    def CollideWith(self, color, characterID):
        if characterID == 1:
            if len(self.data) > 1 and self.data[-1] == color:
                self.destroy_last_color1(color)
                if color == 4: # YELLOW
                    self.pendingBreaks1 = 1
                    self.delayTimer1 = 0.1
                elif color == 5: # MAGENTA
                    self.pendingBreaks1 = 2
                    self.delayTimer1 = 0.1
            else:
                self.add_colors(color, characterID)
        else:
            if len(self.data2) > 1 and self.data2[-1] == color:
                self.destroy_last_color2(color)
                if color == 4: # YELLOW
                    self.pendingBreaks2 = 1
                    self.delayTimer2 = 0.1
                elif color == 5: # MAGENTA
                    self.pendingBreaks2 = 2
                    self.delayTimer2 = 0.1
            else:
                self.add_colors(color, characterID)
        self.Draw(self.centerLedID)

    def destroy_last_color1(self, color):
        from_ = 0
        to = 0
        f = len(self.data) - 1
        for a in range(f, 0, -1):
            if self.data[a] == color:
                self.data.pop()
                if to == 0:
                    to = a + self.centerLedID
            else:
                from_ = self.centerLedID + a
                self.Kill(from_, to, 1, color)
                return                
        if to != 0:
            from_ = self.centerLedID
            self.Kill(from_, to, 1, color)   

    def destroy_last_color2(self, color):
        from_ = 0
        to = 0
        for a in range(len(self.data2) - 1, 0, -1):
            if self.data2[a] == color:
                self.data2.pop()
                if from_ == 0:
                    from_ = self.centerLedID - a
            else:
                to = self.centerLedID - a
                self.Kill(from_, to, 2, color)
                return            
        if from_ != 0:
            to = self.centerLedID
            self.Kill(from_, to, 2, color)
            
    def Kill(self, _from, _to, characterID, color):
        self.damage = int((_to-_from)/1.1)
        if self.damage<2:
            self.damage = 2
        self.game.AddExplotion(_from, _to, characterID, color)
        self.game.OnReward(characterID, self.damage)
        self.state = characterID

    def add_colors(self, color, characterID):
        self.game.Wrong(characterID)
        for _ in range(self.get_block_width(color)):
            if characterID == 1:
                self.data.append(color)
            else:
                self.data2.append(color)
        self.Draw(self.centerLedID)

    def get_block_width(self, color):
        if color == 4 or color == 5:
            return self.bubbleTotalWidth // 2
        return self.bubbleTotalWidth

    def set_new_bubble1(self):
        newColor = urandom.randint(1, self.game.totalColors)
        if newColor == self.currentColor:
            self.set_new_bubble1()
        else:
            self.currentColor = newColor

    def set_new_bubble2(self):
        newColor = urandom.randint(1, self.game.totalColors)
        if newColor == self.currentColor2:
            self.set_new_bubble2()
        else:
            self.currentColor2 = newColor
    
    animState = 0
    loops = 0
    ch  =1
    def GameOver(self, ch):
        self.ch = ch
        self.state = 3
        self.animState = 0
        self.loops = 0
        self.deadTimer = 0
        
    deadTimer = 0
    def AnimDead(self, deltaTime, centerLedID, ch, animated: bool):
        self.ch = ch
        if self.animState == 0:
            if(self.deadTimer<0.4):
                self.game.LoopNote(self.deadTimer/50, ch)
            if(self.deadTimer<0.2):
                if(ch == 2):
                    ledId = 0            
                    for colorID in self.data:
                        ledID = ledId + centerLedID
                        self.SetLed(ledID,colorID)
                        ledId += 1
                else:
                    ledId = 0
                    for colorID in self.data2:                 
                        ledID = centerLedID - ledId
                        self.SetLed(ledID,colorID)
                        ledId += 1
            elif(self.deadTimer<0.4):
                if(ch == 2):
                    ledId = 0            
                    for colorID in self.data:             
                        ledID = ledId + centerLedID
                        self.SetLed2(ledID,colorID)
                        ledId += 1
                else:
                    ledId = 0
                    for colorID in self.data2:                 
                        ledID = centerLedID - ledId
                        self.SetLed2(ledID,colorID)
                        ledId += 1
                    
            elif(self.deadTimer>0.6):
                if self.loops > 4:
                    self.animState = 1
                else:                    
                    self.loops = self.loops+1
                self.deadTimer = 0
                
            self.deadTimer += deltaTime
            return
        if(animated == True):   
            if len(self.data2)> 0:
                self.data2.pop()
            if len(self.data2)> 0:
                self.data2.pop()
            if len(self.data)> 0:
                self.data.pop()            
            if len(self.data)> 0:
                self.data.pop()
                              
            if len(self.data2) <= 0 and len(self.data) <= 0:
                self.game.Summary(ch)
                return  
            
        self.deadTimer += deltaTime
        
        if(self.deadTimer<0.2):
                  
            self.PlayLoopDeath(True)
            ledId = 0            
            for colorID in self.data:             
                ledID = ledId + centerLedID
                self.SetLed(ledID,colorID)
                ledId += 1

            ledId = 0
            for colorID in self.data2:                 
                ledID = centerLedID - ledId
                self.SetLed(ledID,colorID)
                ledId += 1
                
        else:
            self.PlayLoopDeath(False)
            self.deadTimer = 0
            
    def SetLed(self, l : int, c: int):
        if l >= 0 and l < self.numLeds:
            self.game.SetLed(l,c)
            
    def SetLed2(self, l : int, c: int):
        if l >= 0 and l < self.numLeds:
            self.game.SetLed2(l,c)
        
    def PlayLoopDeath(self, on : bool):
        v = 0
        if on:
            v =  (len(self.data2) + len(self.data)) / self.numLeds
        else:
            v = 0
        self.game.LoopNote(v, self.ch)
            
        



