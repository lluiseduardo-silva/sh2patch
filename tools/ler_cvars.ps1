# Le (somente leitura) os valores efetivos no processo do jogo aberto.
Add-Type 'using System;using System.Runtime.InteropServices;public class M{[DllImport("kernel32")]public static extern IntPtr OpenProcess(int a,bool b,int c);[DllImport("kernel32")]public static extern bool ReadProcessMemory(IntPtr h,IntPtr a,byte[] b,int n,out IntPtr r);}'
$p=Get-Process SHProto-Win64-Shipping -ErrorAction Stop; $h=[M]::OpenProcess(0x410,$false,$p.Id); $b=$p.MainModule.BaseAddress.ToInt64()
$t=[ordered]@{'r.RayTracing.Geometry.MaxBuiltPrimitivesPerFrame'=0x7e28824;'r.pso.PrecompileThreadPoolPercentOfHardwareThreads'=0x7e27dcc;'r.pso.PrecompileThreadPoolSize'=0x825e1ec;'r.PSOPrecaching'=0x825e1e4;'r.RayTracing.NonBlockingPipelineCreation'=0x7e19d8c;'s.ForceGCAfterLevelStreamedOut'=0x7ea9ab4;'s.ContinuouslyIncrementalGC'=0x7ea9ab8;'gc.MultithreadedDestruction'=0x8162da0;'r.HZBOcclusion'=0x8220704;'r.AllowOcclusionQueries'=0x8220708;'r.Shadow.CacheWholeSceneShadows'=0x7e1a29c;'r.Shadow.WholeSceneShadowCacheMb'=0x7e1a2a8;'r.Shadow.MaxNumPointShadowCacheUpdatesPerFrame'=0x7e1a2a0}
foreach($k in $t.Keys){$x=New-Object byte[] 4;$r=[IntPtr]::Zero;[void][M]::ReadProcessMemory($h,[IntPtr]($b+$t[$k]),$x,4,[ref]$r);"$k = $([BitConverter]::ToInt32($x,0))"}
$x=New-Object byte[] 4;foreach($k in @(@('s.LevelStreamingActorsUpdateTimeLimit',0x7ea9a98),@('s.AsyncLoadingTimeLimit',0x7ea9a90),@('s.UnregisterComponentsTimeLimit',0x7ea9ab0))){[void][M]::ReadProcessMemory($h,[IntPtr]($b+$k[1]),$x,4,[ref]$r);"$($k[0]) = $([BitConverter]::ToSingle($x,0))"}

# r.RenderTargetPoolMin e um TAutoConsoleVariable: o valor fica atras de um ponteiro (objeto+16).
$q=New-Object byte[] 8;[void][M]::ReadProcessMemory($h,[IntPtr]($b+0x8064580+16),$q,8,[ref]$r);$d=[BitConverter]::ToInt64($q,0)
[void][M]::ReadProcessMemory($h,[IntPtr]$d,$q,8,[ref]$r);"r.RenderTargetPoolMin = $([BitConverter]::ToInt32($q,0)) / $([BitConverter]::ToInt32($q,4)) (jogo / render)"
