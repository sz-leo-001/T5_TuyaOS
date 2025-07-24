  - 芯片原厂SDK:项目号+芯片号+版本号。
  - 项目分支： 项目号+芯片号+release
              项目号+芯片号+develop
              项目号+芯片号+feature
              项目号+芯片号+hotfix
                     develop是我们平时维护开发的主分支。
                     release是我们每次发版本的分支。然后合并到develop中，并且删除该分支。
                     hotfix用于紧急修复生产环境中的问题。然后合并到develop中，并且删除该分支。
                     feature用来开发新功能，然后合并到develop和master中，并删除feature分支。
      例如：今日发布版本，develop合并到release中然后测试以及提交测试bug，没问题后在合并到develop分支并且删除release分支。             
   注意：发布版本日，不能再有新功能合并到develop中，发布后再合并。

T5_TuyaOS-3.12.10    是基础版本，集成了单模态的语音输入
T5_TuyaOS-3.12.11    是集成了多模态（语音和拍照）输入，还有一个显示样例
T5_TuyaOS-3.12.12    ai toy重新构建了传数据的逻辑;
                     增加了唤醒模式的记忆功能;
                     增加了从内部flash文件系统读取 gif表情的功能;