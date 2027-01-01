' Points the "Settlers United" shortcuts at su-start.exe, so CrossOver's own icon uses it.
Set sh = CreateObject("WScript.Shell")
For Each f In Array("C:\ProgramData\Microsoft\Windows\Start Menu\Programs\Settlers United.lnk", "C:\users\Public\Desktop\Settlers United.lnk")
  Set l = sh.CreateShortcut(f)
  l.TargetPath = "C:\su-start.exe"
  l.IconLocation = "C:\Program Files\Settlers United\Settlers United.exe,0"
  l.Description = "Settlers United"
  l.Save
Next
