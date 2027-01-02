' Points the "Settlers United" shortcuts at su-start.exe, so CrossOver's own icon uses it.
' su-start.exe copies C:\su-start.lnk over the other two after an SU update, which resets them.
Set sh = CreateObject("WScript.Shell")
For Each f In Array("C:\su-start.lnk", "C:\ProgramData\Microsoft\Windows\Start Menu\Programs\Settlers United.lnk", "C:\users\Public\Desktop\Settlers United.lnk")
  Set l = sh.CreateShortcut(f)
  l.TargetPath = "C:\su-start.exe"
  l.IconLocation = "C:\Program Files\Settlers United\Settlers United.exe,0"
  l.Description = "Settlers United"
  l.Save
Next
