$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
Set-Location "$PSScriptRoot/.."
$sizes=16,20,24,32,40,48,64,96,128,256

$design=ConvertFrom-Json -NoEnumerate -InputObject '["02","Sonne-V","",[["#FFDA5E","#F08306","M 10 204 L 10 51 C 10 39 18 31 30 31 L 93 31 C 112 31 115 56 132 56 L 224 56 C 236 56 244 64 244 76 L 244 200 C 244 214 235 223 218 223 L 30 223 C 18 223 10 215 10 204 Z"],["#C17519","#AD5400","M 14 126 L 14 98 L 239 70 L 239 170 Z"],["#FFF9ED","#FFE3AD","M 27 91 L 218 72 L 228 179 L 27 203 Z"],["#FFF6A3","#FFB500","M 9 120 C 8 108 15 102 27 102 L 230 102 C 242 102 249 108 248 120 L 242 205 C 241 218 234 225 220 225 L 36 225 C 22 225 15 218 14 205 Z"],["#FFE365","#FFA409","M 9 125 C 8 113 15 107 27 107 L 230 107 C 242 107 249 113 248 125 L 242 205 C 241 218 234 225 220 225 L 36 225 C 22 225 15 218 14 205 Z"],["#A94B08","#A04803","M 153 155 L 170 155 L 185 183 L 200 155 L 217 155 L 193 199 L 177 199 Z"]]]'
$images=foreach($n in $sizes){
 $img=[Drawing.Bitmap]::new($n,$n)
 $g=[Drawing.Graphics]::FromImage($img)
 $g.SmoothingMode=[Drawing.Drawing2D.SmoothingMode]::AntiAlias
 $g.PixelOffsetMode=[Drawing.Drawing2D.PixelOffsetMode]::Half
 $g.ScaleTransform($n/256,$n/256)

 foreach($layer in $design[3]){
    $p=[Drawing.Drawing2D.GraphicsPath]::new()
    $t=$layer[2].Split(' ')
    $i=0
    while($i -lt $t.Length){
       $cmd=$t[$i++]
       if($cmd -eq 'M'){$a=[int]$t[$i++];$b=[int]$t[$i++]}
       elseif($cmd -eq 'L'){$u=[int]$t[$i++];$v=[int]$t[$i++];$p.AddLine($a,$b,$u,$v);$a=$u;$b=$v}
       elseif($cmd -eq 'C'){
         $u=[int]$t[$i++];$v=[int]$t[$i++];$j=[int]$t[$i++];$k=[int]$t[$i++];$q=[int]$t[$i++];$r=[int]$t[$i++]
         $p.AddBezier($a,$b,$u,$v,$j,$k,$q,$r);$a=$q;$b=$r
       }elseif($cmd -eq 'Z'){$p.CloseFigure()}else{throw $cmd}
    }
    $brush=[Drawing.Drawing2D.LinearGradientBrush]::new([Drawing.Point]::new(0,25),[Drawing.Point]::new(0,232),[Drawing.ColorTranslator]::FromHtml($layer[0]),[Drawing.ColorTranslator]::FromHtml($layer[1]))
    $g.FillPath($brush,$p);$brush.Dispose();$p.Dispose()
 }
 $mem=[IO.MemoryStream]::new()
 $img.Save($mem,[Drawing.Imaging.ImageFormat]::Png)
 if($n -eq 256){[IO.File]::WriteAllBytes("$pwd\docs\Veyndir.png",$mem.ToArray())}
 ,$mem.ToArray()
 $g.Dispose();$img.Dispose();$mem.Dispose()
}
$w=[IO.BinaryWriter]::new([IO.File]::Create("$pwd\assets\Veyndir.ico"))
$w.Write([uint16]0);$w.Write([uint16]1);$w.Write([uint16]$sizes.Count)
$offset=6+16*$sizes.Count
for($i=0;$i -lt $sizes.Count;$i++){
 $s=[byte]($sizes[$i]%256)
 $w.Write($s);$w.Write($s);$w.Write([uint16]0);$w.Write([uint16]1);$w.Write([uint16]32)
 $w.Write([int]$images[$i].Length);$w.Write([int]$offset);$offset+=$images[$i].Length
}
foreach($image in $images){$w.Write([byte[]]$image)}
$w.Close()
