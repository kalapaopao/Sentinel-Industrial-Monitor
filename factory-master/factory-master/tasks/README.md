
Model\0526.onnx
inputs:
  images: float16 [1, 3, 640, 640]
outputs:
  output: float32 [1, 25200, 22]

onnx转engine：
``` bash
echo $PATH | grep tensorrt # 没有输出的话：
    echo 'export PATH=$PATH:/usr/src/tensorrt/bin' >> ~/.bashrc && source ~/.bashrc

trtexec --onnx=yolov5s.onnx --saveEngine=yolov5s.engine --fp16
```

0到7是四个关键点，顺序从左上角开始逆时针；8是置信度，9到12是颜色（红蓝灰紫），13到21是数字  

G（哨兵）
1（一号）
2（二号）	
3（三号）	
4（四号）	
5（五号）	
O（前哨站）
Bs（基地）
Bb（基地大装甲）

使用指南：  
1、海康相机低曝光、高增益

2、烧饼使用模型时建议把置信度调高，避免误识别  

3、误识别一般只是闪过一帧，自瞄有连续三帧识别才锁敌的话问题不大   