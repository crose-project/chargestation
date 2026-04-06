# Charge Station

* 4 channel station with time delayed power on charger
* Arduino Pro Micro (=Arduino leonardo integrated USB)
* TFT 2x16
* 4 x closing button
  
# Claude prompt
* Create C++ code for Arduino Pro Micro
* The arduino should control 4 independent channels (via GPIO), each triggered by a separate button (via GPIO).
* Channel button press:
  * first: power on
  * second: delayed on (90 minutes delay time until on)
  * third: off
* An I2C LCD 2x16 display shows status of all 4 channels.
  * The 2 x 16 is divided in 4 quarter: first line channel 1 and 2, second line channel 3 and 4
  * Each channel shows:
    * The channel number, state, minutes
    * Example:
      * "1 off  |2 off   " - we need the '|' to separate the channels, so the left channel only have 7 chars.
      * "1 on120|2 on 65 " - the numbers show the minutes how long it is already powered on (120 minutes for channel 1, 65 minutes for channel 2).
      * "1wait90|2 wait90" - the numbers are a count down in minutes to 0 until the power is switched on.
      * The same for the second line with channel 3 and 4.
* The maximum 'power on' time is 600 minutes, after that the channel goes off.
* The display is updated frequently, so it shows always the correct state and minutes.
* The Display background light:
  * After a button press on for two minutes. Than goes off.
  * If there is a state change on a channel, on for 20 seconds.

  
