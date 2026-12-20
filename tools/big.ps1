# Leer archivos .big de los BFME: . F:\gow2port\herramientas\bfme\big.ps1
# Leer-Big ruta -> "nombre|posicion|largo"; Sacar ruta pos largo -> bytes; [RefPack]::Un(bytes) descomprime los .map (EAR\0).
Add-Type -TypeDefinition @'
public static class RefPack { public static byte[] Un(byte[] s){ int p=0; if(s[0]=='E'&&s[1]=='A'&&s[2]=='R') p=8; int f=(s[p]<<8)|s[p+1]; p+=2; bool big=(f&0x8000)!=0; if((f&0x100)!=0) p+=big?4:3; int n=0; for(int i=0;i<(big?4:3);i++) n=(n<<8)|s[p++]; byte[] d=new byte[n]; int o=0;
 while(o<n){ int c=s[p++],lit,len=0,off=0; if((c&0x80)==0){int b=s[p++]; lit=c&3; off=((c&0x60)<<3)+b+1; len=((c>>2)&7)+3;} else if((c&0x40)==0){int b=s[p++],e=s[p++]; lit=b>>6; off=((b&0x3f)<<8)+e+1; len=(c&0x3f)+4;} else if((c&0x20)==0){int b=s[p++],e=s[p++],g=s[p++]; lit=c&3; off=((c&0x10)<<12)+(b<<8)+e+1; len=((c>>2)&3)*256+g+5;} else if(c<0xFC){lit=((c&0x1f)+1)*4;} else {lit=c&3;}
 for(int i=0;i<lit&&o<n;i++) d[o++]=s[p++]; for(int i=0;i<len&&o<n;i++){ d[o]=d[o-off]; o++; } if(c>=0xFC) break; } return d; } }
'@
function Sacar($big,$of,$n){ $s=[IO.File]::OpenRead($big); $b=New-Object byte[] $n; $s.Position=$of; [void]$s.Read($b,0,$n); $s.Close(); ,$b }
function Leer-Big($f){ $s=[IO.File]::OpenRead($f); $b=New-Object IO.BinaryReader $s; [void]$b.ReadBytes(8); $n=[Net.IPAddress]::NetworkToHostOrder($b.ReadInt32()); [void]$b.ReadInt32(); $sb=New-Object Text.StringBuilder; $out=for($i=0;$i -lt $n;$i++){ $of=[Net.IPAddress]::NetworkToHostOrder($b.ReadInt32()); $ta=[Net.IPAddress]::NetworkToHostOrder($b.ReadInt32()); [void]$sb.Clear(); while(($c=$b.ReadByte()) -ne 0){[void]$sb.Append([char]$c)}; "$($sb.ToString())|$of|$ta" }; $s.Close(); $out }
# Armar-Big salida, lista de @(nombre, bytes)
function Armar-Big($sal,$lista){ $L=[Text.Encoding]::Latin1; $cab=16; foreach($e in $lista){ $cab+=9+$L.GetByteCount($e[0]) }
  $o=[IO.File]::Create($sal); $w=New-Object IO.BinaryWriter $o; $N={param($v) [Net.IPAddress]::HostToNetworkOrder([int]$v)}
  $tot=$cab; foreach($e in $lista){ $tot+=$e[1].Length }
  $w.Write($L.GetBytes('BIGF')); $w.Write([int]$tot); $w.Write([int](& $N $lista.Count)); $w.Write([int](& $N $cab)); $p=$cab
  foreach($e in $lista){ $w.Write([int](& $N $p)); $w.Write([int](& $N $e[1].Length)); $w.Write($L.GetBytes($e[0])); $w.Write([byte]0); $p+=$e[1].Length }
  foreach($e in $lista){ $w.Write([byte[]]$e[1]) }; $w.Close() }
