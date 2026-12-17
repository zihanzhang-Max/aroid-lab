const {env}=require('./config'); App({onLaunch(){wx.cloud.init({env,traceUser:true})}})
